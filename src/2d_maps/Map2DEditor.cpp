#include <2d_maps/Map2DEditor.h>
#include <2d_maps/IndexedMapImport.h>
#include <wx/dcclient.h>
#include <wx/dcmemory.h>
#include <wx/dcbuffer.h>
#include <algorithm>
#include <cmath>
#include <main/ImageBufferWx.h>
#include <main/TilePaint.h>

wxBEGIN_EVENT_TABLE(Map2DEditor, wxHVScrolledWindow)
EVT_PAINT(Map2DEditor::OnPaint)
EVT_SIZE(Map2DEditor::OnSize)
EVT_MOTION(Map2DEditor::OnMouseMove)
EVT_LEAVE_WINDOW(Map2DEditor::OnMouseLeave)
EVT_LEFT_DOWN(Map2DEditor::OnMouseDown)
EVT_RIGHT_DOWN(Map2DEditor::OnMouseDown)
EVT_LEFT_UP(Map2DEditor::OnMouseUp)
EVT_RIGHT_UP(Map2DEditor::OnMouseUp)
EVT_MOUSE_CAPTURE_LOST(Map2DEditor::OnCaptureLost)
EVT_LEFT_DCLICK(Map2DEditor::OnDoubleClick)
wxEND_EVENT_TABLE()

wxDEFINE_EVENT(EVT_MAP_SELECT, wxCommandEvent);
wxDEFINE_EVENT(EVT_MAP_TILE_PICK, wxCommandEvent);
wxDEFINE_EVENT(EVT_MAP_HOVER, wxCommandEvent);
wxDEFINE_EVENT(EVT_MAP_EDIT_REQUEST, wxCommandEvent);
wxDEFINE_EVENT(EVT_MAP_CHANGE, wxCommandEvent);

using namespace Landstalker;

Map2DEditor::Map2DEditor(wxWindow* parent)
	: wxHVScrolledWindow(parent, wxID_ANY),
	  m_map(nullptr),
	  m_map_entry(nullptr),
	  m_tileset(nullptr),
	  m_g(nullptr),
	  m_active_palette(nullptr),
	  m_mode(Map2DEditor::Mode::SELECT),
	  m_pixelsize(8),
	  m_selectedtile(-1),
	  m_hoveredtile(-1),
	  m_enabletilenumbers(true),
	  m_enableborders(true),
	  m_enablealpha(true),
      m_drawtile(Tile(0))
{
	SetRowColumnCount(0, 0);
	SetBackgroundStyle(wxBG_STYLE_PAINT);

	InitialiseBrushesAndPens();
}

Map2DEditor::~Map2DEditor()
{
	CancelPendingEdits();
}

void Map2DEditor::CancelPendingEdits()
{
	// A move erases its source as soon as the mouse goes down. Restore the old
	// map before changing the shared pointer or discarding the drag snapshot.
	if (m_sel_snapshot && m_map) *m_map = std::move(*m_sel_snapshot);
	if (m_stroke_snapshot && m_map) *m_map = std::move(*m_stroke_snapshot);
	ResetBoxSelectionState();
}

void Map2DEditor::ClearGameData()
{
	CancelPendingEdits();
	m_undo_stack.clear();
	m_redo_stack.clear();
	m_cell_clipboard = {};
	m_g.reset();
	m_map.reset();
	m_map_entry.reset();
	m_tileset.reset();
	m_active_palette.reset();
	m_tiles_bmp.reset();
	m_selectedtile = m_hoveredtile = -1;
	SetRowColumnCount(0, 0);
	Refresh();
}

bool Map2DEditor::ReplaceMap(Tilemap2D map)
{
	if (!m_map || !m_map_entry || !m_tileset ||
	    !IndexedMapImport::FitsPreview(map.GetWidth(), map.GetHeight(), *m_tileset)) return false;
	*m_map = std::move(map);
	m_map_entry->SetBase(m_map->GetBase());
	m_map_entry->SetCompression(m_map->GetCompression());
	RedrawAll();
	FireEvent(EVT_MAP_CHANGE, "");
	return true;
}

bool Map2DEditor::Open(std::shared_ptr<Tilemap2DEntry> map)
{
	if (!m_g || !map || !map->GetData() || !map->GetData()->GetWidth() || !map->GetData()->GetHeight())
		return false;
	auto tiles = m_g->GetTileset(map->GetTileset());
	if (!tiles || !tiles->GetData() || !tiles->GetData()->GetTileCount() ||
	    !IndexedMapImport::FitsPreview(map->GetData()->GetWidth(), map->GetData()->GetHeight(), *tiles->GetData()))
		return false;
	auto palette = m_g->GetPalette(tiles->GetDefaultPalette());
	if (!palette || !palette->GetData() || !palette->GetData()->ColourInRange(15))
	{
		// The saved display palette may have been removed since this map was last opened.
		const auto& palettes = m_g->GetAllPalettes();
		const auto fallback = std::find_if(palettes.begin(), palettes.end(), [](const auto& item) {
			return item.second && item.second->GetData() && item.second->GetData()->ColourInRange(15);
		});
		if (fallback == palettes.end()) return false;
		palette = fallback->second;
	}
	CancelPendingEdits();
	m_map_entry = map;
	m_map = map->GetData();
	m_tileset = tiles->GetData();
	m_active_palette = palette;
	RedrawAll();
	return true;
}

void Map2DEditor::RedrawAll()
{
	if (!m_map) return;
	SetRowColumnCount(m_map->GetHeight(), m_map->GetWidth());
	// Also reached after an import replaces the map wholesale: any selection, float or
	// in-progress operation refers to content (and possibly dimensions) that no longer
	// exist, and a stale rectangle would index out of bounds.
	ResetBoxSelectionState();
	m_undo_stack.clear();
	m_redo_stack.clear();
	SetDrawTile(0);
	m_selectedtile = 0;
	m_hoveredtile = -1;
	m_mode = Mode::SELECT;
	if (m_tileset) ScrollToRowColumn(0, 0);
	ForceRedraw();
}

void Map2DEditor::RedrawTiles(int index)
{
	if (!m_map) return;
	if (index == -1)
	{
		ForceRedraw();
		return;
	}
	if (m_drawtile.GetIndex() == index)
	{
		m_drawtile_bmp = wxNullBitmap;
		if (m_shape_active) RefreshShapeRect();
		else if (IsDrawMode(m_mode)) RefreshMapTile(m_hoveredtile);
	}
	if (m_sel_floating && std::any_of(m_float_tiles.begin(), m_float_tiles.end(),
		[index](const Tile& tile) { return tile.GetIndex() == index; }))
	{
		m_float_bmp.reset();
		RefreshBoxRect(m_sel_rect);
	}
	for (int y = 0; y < GetTilemapHeight(); ++y)
	{
		for (int x = 0; x < GetTilemapWidth(); ++x)
		{
			if (m_map->GetTile(x, y).GetIndex() != index) continue;
			const int cell = ToIndex({x, y});
			MarkDirty(cell);
			if (m_tiles_bmp_dirty)
			{
				Refresh(false);
				return;
			}
			RefreshMapTile(cell, false);
		}
	}
}

void Map2DEditor::SetCell(const Tile& tile, int x, int y)
{
	m_map->SetTile(tile, x, y);
	MarkDirty(ToIndex({x, y}));
}

void Map2DEditor::MarkDirty(int index)
{
	if (m_tiles_bmp_dirty) return;
	m_dirty_cells.insert(index);
	// For a dense edit one contiguous render is cheaper than patching individual tiles.
	if (m_dirty_cells.size() > m_map->GetWidth() * m_map->GetHeight() / 2)
	{
		m_tiles_bmp_dirty = true;
		m_dirty_cells.clear();
	}
}

void Map2DEditor::RefreshMapTile(int tile, bool includeBorder)
{
	// Repaints a single cell. Hover and edits happen per mouse event, and a full-window
	// Refresh for each is what made the cursor lag.
	if ((tile < 0) || !m_tileset || !m_map)
	{
		return;
	}
	const int cellwidth = m_tileset->GetTileWidth() * m_pixelsize;
	const int cellheight = m_tileset->GetTileHeight() * m_pixelsize;
	const int w = GetTilemapWidth();
	if ((cellwidth <= 0) || (cellheight <= 0) || (w <= 0))
	{
		return;
	}
	wxRect rect((tile % w - static_cast<int>(GetVisibleColumnsBegin())) * cellwidth,
	            (tile / w - static_cast<int>(GetVisibleRowsBegin())) * cellheight,
	            cellwidth, cellheight);
	// Only hover and selection pens can extend beyond the cell artwork.
	if (includeBorder) rect.Inflate(2);
	if (rect.Intersects(GetClientRect())) RefreshRect(rect, false);
}

void Map2DEditor::SetPixelSize(int n)
{
	n = std::clamp(n, 1, 16);
	if (n == m_pixelsize) return;
	m_pixelsize = n;
	wxVarHScrollHelper::RefreshAll();
	wxVarVScrollHelper::RefreshAll();
}

void Map2DEditor::SetActivePalette(const std::string& name)
{
	if (m_g == nullptr)
	{
		return;
	}
	auto palette = m_g->GetPalette(name);
	if (palette && palette->GetData() && palette->GetData()->ColourInRange(15) && palette != m_active_palette)
	{
		m_active_palette = palette;
		ForceRedraw();
	}
}

bool Map2DEditor::SetTileset(const std::string& name)
{
	auto entry = m_g ? m_g->GetTileset(name) : nullptr;
	if (!entry || !entry->GetData() || !entry->GetData()->GetTileCount() ||
	    !IndexedMapImport::FitsPreview(GetTilemapWidth(), GetTilemapHeight(), *entry->GetData()))
		return false;
	m_tileset = entry->GetData();
	ForceRedraw();
	return true;
}

bool Map2DEditor::CanResize(size_t width, size_t height) const
{
	return m_map && m_tileset &&
	       (m_map->GetCompression() == Tilemap2D::Compression::NONE || (width <= 255 && height <= 255)) &&
	       IndexedMapImport::FitsPreview(width, height, *m_tileset);
}

void Map2DEditor::SetMapProperties(uint16_t base, uint8_t left, uint8_t top)
{
	if (!m_map || HasCapture() ||
	    (m_map->GetBase() == base && m_map->GetLeft() == left && m_map->GetTop() == top))
		return;
	ClearBoxSelection();
	PushUndo();
	const bool baseChanged = m_map->GetBase() != base;
	m_map_entry->SetBase(base);
	m_map->SetLeft(left);
	m_map->SetTop(top);
	if (baseChanged) ForceRedraw();
	FireEvent(EVT_MAP_CHANGE, "");
}

int Map2DEditor::GetTilemapWidth() const
{
	return m_map ? m_map->GetWidth() : 0;
}

int Map2DEditor::GetTilemapHeight() const
{
	return m_map ? m_map->GetHeight() : 0;
}

void Map2DEditor::SetMode(const Map2DEditor::Mode& mode)
{
	if (m_mode == mode)
	{
		return;
	}
	// Switching mode confirms a pending paste and drops the box selection.
	if (m_sel_drag != SelDrag::None)
	{
		CancelBoxDrag();
	}
	if (m_shape_active)
	{
		CancelShapeDrag();
	}
	if (m_stroke_active) EndStroke();
	ClearBoxSelection();
	m_mode = mode;
	RefreshMapTile(m_hoveredtile);
}

bool Map2DEditor::IsShapeMode(Mode mode)
{
	return (mode == Mode::LINE) || (mode == Mode::RECTANGLE_OUTLINE) ||
	       (mode == Mode::RECTANGLE_FILLED) || (mode == Mode::CIRCLE_OUTLINE) ||
	       (mode == Mode::CIRCLE_FILLED);
}

bool Map2DEditor::IsDrawMode(Mode mode)
{
	return (mode == Mode::PENCIL) || (mode == Mode::FILL) || IsShapeMode(mode);
}

Map2DEditor::Mode Map2DEditor::GetMode() const
{
	return m_mode;
}

void Map2DEditor::SetDrawTile(const Tile& tile)
{
	if (m_drawtile == tile) return;
	m_drawtile = tile;
	m_drawtile_bmp = wxNullBitmap;
	// The hover and shape previews render the draw tile, so cycling it with +/- (or
	// picking a new one) has to repaint them to be visible.
	if (IsDrawMode(m_mode) && IsHoverValid())
	{
		RefreshMapTile(m_hoveredtile);
	}
	if (m_shape_active)
	{
		RefreshShapeRect();
	}
}

Tile Map2DEditor::GetDrawTile()
{
	return m_drawtile;
}

bool Map2DEditor::GetTileNumbersEnabled() const
{
	return m_enabletilenumbers;
}

void Map2DEditor::SetTileNumbersEnabled(bool enabled)
{
	if (m_enabletilenumbers != enabled)
	{
		m_enabletilenumbers = enabled;
		Refresh(false);
	}
}

bool Map2DEditor::GetAlphaEnabled() const
{
	return m_enablealpha;
}

void Map2DEditor::SetAlphaEnabled(bool enabled)
{
	if (m_enablealpha != enabled)
	{
		m_enablealpha = enabled;
		Refresh(false);
	}
}

bool Map2DEditor::GetBordersEnabled() const
{
	return m_enableborders;
}

void Map2DEditor::SetBordersEnabled(bool enabled)
{
	if (m_enableborders != enabled)
	{
		m_enableborders = enabled;
		Refresh(false);
	}
}

bool Map2DEditor::IsSelectionValid() const
{
	return IsPositionValid(GetSelection());
}

Map2DEditor::TilePosition Map2DEditor::GetSelection() const
{
	return ToPosition(m_selectedtile);
}

void Map2DEditor::SetSelection(const Map2DEditor::TilePosition& tp)
{
	SelectTile(tp);
}

bool Map2DEditor::IsHoverValid() const
{
	return IsPositionValid(GetHover());
}

Map2DEditor::TilePosition Map2DEditor::GetHover() const
{
	return ToPosition(m_hoveredtile);
}

Tile Map2DEditor::GetSelectedTile() const
{
	return GetTileAtPosition(GetSelection());
}

void Map2DEditor::SetSelectedTile(const Tile& tile)
{
	SetTileAtPosition(GetSelection(), tile);
}

Tile Map2DEditor::GetTileAtPosition(const TilePosition& tp) const
{
	if (IsPositionValid(tp))
	{
		return m_map->GetTile(tp.x, tp.y);
	}
	else
	{
		return Tile(0xFFFF);
	}
}

void Map2DEditor::SetTileAtPosition(const TilePosition& tp, const Tile& tile)
{
	// No-op writes are skipped so repeated pencil clicks don't pollute the undo history.
	if (!IsPositionValid(tp) || (m_map->GetTile(tp.x, tp.y) == tile))
	{
		return;
	}
	PushUndo();
	SetCell(tile, tp.x, tp.y);
	RefreshMapTile(ToIndex(tp), false);
	FireEvent(EVT_MAP_CHANGE, std::to_string(ToIndex(tp)));
}

bool Map2DEditor::CanUndo() const
{
	return m_sel_floating || (!m_undo_stack.empty() &&
		CanResize(m_undo_stack.back().GetWidth(), m_undo_stack.back().GetHeight()));
}

bool Map2DEditor::CanRedo() const
{
	return !m_sel_floating && !m_redo_stack.empty() &&
		CanResize(m_redo_stack.back().GetWidth(), m_redo_stack.back().GetHeight());
}

void Map2DEditor::Undo()
{
	if (m_sel_drag != SelDrag::None) { CancelBoxDrag(); return; }
	if (m_sel_floating) { CancelActiveBoxOp(); return; }
	if (m_stroke_active) { CancelStroke(); return; }
	if (m_shape_active) { CancelShapeDrag(); return; }
	if (!CanUndo())
	{
		return;
	}
	m_redo_stack.push_back(*m_map);
	auto state = std::move(m_undo_stack.back());
	m_undo_stack.pop_back();
	RestoreHistoryState(std::move(state));
}

void Map2DEditor::Redo()
{
	if (!m_map || !CanRedo() || HasCapture())
	{
		return;
	}
	m_undo_stack.push_back(*m_map);
	auto state = std::move(m_redo_stack.back());
	m_redo_stack.pop_back();
	RestoreHistoryState(std::move(state));
}

void Map2DEditor::PushUndo()
{
	if (!m_map)
	{
		return;
	}
	PushUndoState(Landstalker::Tilemap2D(*m_map));
}

void Map2DEditor::PushUndoState(Landstalker::Tilemap2D&& state)
{
	// A new edit invalidates anything that was undone.
	m_redo_stack.clear();
	m_undo_stack.push_back(std::move(state));
	while (m_undo_stack.size() > 100)
	{
		m_undo_stack.pop_front();
	}
}

void Map2DEditor::RestoreHistoryState(Landstalker::Tilemap2D state)
{
	// Take ownership before resetting the selection. CancelBoxDrag passes the
	// snapshot owned by that very selection.
	if (HasBoxSelection()) RefreshBoxRect(m_sel_rect);
	ResetBoxSelectionState();
	const bool resized = state.GetWidth() != m_map->GetWidth() || state.GetHeight() != m_map->GetHeight();
	if (!resized && state.GetBase() == m_map->GetBase() && !m_tiles_bmp_dirty)
	{
		// History stores whole maps. Compare their cells before replacing the data
		// so a small undo doesn't require rendering the entire bitmap.
		for (int y = 0; y < GetTilemapHeight() && !m_tiles_bmp_dirty; ++y)
		{
			for (int x = 0; x < GetTilemapWidth(); ++x)
			{
				if (state.GetTile(x, y) == m_map->GetTile(x, y)) continue;
				const int cell = x + y * GetTilemapWidth();
				MarkDirty(cell);
				if (m_tiles_bmp_dirty) break;
				RefreshMapTile(cell, false);
			}
		}
	}
	else
	{
		m_tiles_bmp_dirty = true;
	}
	*m_map = std::move(state);
	if (m_map_entry) m_map_entry->SetBase(m_map->GetBase());
	if (!resized)
	{
		if (m_tiles_bmp_dirty) ForceRedraw();
		FireEvent(EVT_MAP_CHANGE, "");
		return;
	}
	// A restored state can have different dimensions, invalidating selection and layout.
	SetRowColumnCount(m_map->GetHeight(), m_map->GetWidth());
	const int count = static_cast<int>(m_map->GetWidth() * m_map->GetHeight());
	if (m_selectedtile >= count)
	{
		m_selectedtile = -1;
	}
	if (m_hoveredtile >= count)
	{
		m_hoveredtile = -1;
	}
	ForceRedraw();
	FireEvent(EVT_MAP_CHANGE, "");
}

bool Map2DEditor::IsPositionValid(const TilePosition& tp) const
{
	bool valid = (tp.x >= 0 && tp.x < GetTilemapWidth());
	valid = valid && (tp.y >= 0 && tp.y < GetTilemapHeight());
	return valid;
}

wxCoord Map2DEditor::OnGetRowHeight(size_t /*row*/) const
{
	if (m_tileset)
	{
		return wxCoord(m_pixelsize * m_tileset->GetTileHeight());
	}
	else
	{
		return 0;
	}
}

wxCoord Map2DEditor::OnGetColumnWidth(size_t /*column*/) const
{
	if (m_tileset)
	{
		return wxCoord(m_pixelsize * m_tileset->GetTileWidth());
	}
	else
	{
		return 0;
	}
}

const wxBitmap& Map2DEditor::DrawTileBitmap()
{
	if (!m_drawtile_bmp.IsOk() && m_drawtile.GetIndex() < m_tileset->GetTileCount())
	{
		m_drawtile_bmp = MakeTileBitmap(m_tileset->GetTileBGRA(m_drawtile, *GetSelectedPalette()),
			m_tileset->GetTileWidth(), m_tileset->GetTileHeight());
	}
	return m_drawtile_bmp;
}

void Map2DEditor::UpdateTilesBitmap()
{
	wxAlphaPixelData pixels(*m_tiles_bmp);
	if (!pixels)
	{
		RenderTilesBitmap();
		return;
	}
	const int tw = m_tileset->GetTileWidth(), th = m_tileset->GetTileHeight();
	ImageBufferWx buf;
	const auto palette = GetSelectedPalette();
	wxImage image;
	Tile previous;
	for (int index : m_dirty_cells)
	{
		const auto pos = ToPosition(index);
		if (!IsPositionValid(pos)) continue;
		const auto tile = m_map->GetTile(pos.x, pos.y);
		// Fills and repeated instances of a source tile can share one conversion.
		if (!image.IsOk() || previous != tile)
		{
			buf.Resize(tw, th);
			if (tile.GetIndex() < m_tileset->GetTileCount())
				buf.InsertTile(0, 0, 0, tile, *m_tileset, false);
			image = buf.MakeImage({palette}, true);
			previous = tile;
		}
		TilePaint::CopyPixels(pixels, image, pos.x * tw, pos.y * th);
	}
	m_dirty_cells.clear();
}

void Map2DEditor::RenderTilesBitmap()
{
	// The whole map at native resolution in one image, rebuilt only when the map data or
	// palette changes. Building a bitmap per tile per paint made opening the editor crawl.
	if ((m_tileset == nullptr) || (m_map == nullptr))
	{
		return;
	}
	const int tw = static_cast<int>(m_tileset->GetTileWidth());
	const int th = static_cast<int>(m_tileset->GetTileHeight());
	const int w = static_cast<int>(m_map->GetWidth());
	const int h = static_cast<int>(m_map->GetHeight());
	ImageBufferWx buf(w * tw, h * th);
	for (int y = 0; y < h; ++y)
	{
		for (int x = 0; x < w; ++x)
		{
			const auto tile = m_map->GetTile(x, y);
			if (tile.GetIndex() < m_tileset->GetTileCount())
				buf.InsertTile(x * tw, y * th, 0, tile, *m_tileset, false);
		}
	}
	m_tiles_bmp = std::make_unique<wxBitmap>(buf.MakeImage({ GetSelectedPalette() }, true));
	m_dirty_cells.clear();
	m_tiles_bmp_dirty = false;
}

void Map2DEditor::DrawSelectionBorders(wxDC& dc)
{
	const int cellwidth = m_tileset->GetTileWidth() * m_pixelsize;
	const int cellheight = m_tileset->GetTileHeight() * m_pixelsize;
	if (IsHoverValid())
	{
		const auto tp = GetHover();
		dc.SetBrush(*wxTRANSPARENT_BRUSH);
		dc.SetPen(*m_highlighted_border_pen);
		if (m_hoveredtile == m_selectedtile)
		{
			dc.DrawRectangle({ tp.x * cellwidth + 1, tp.y * cellheight + 1, cellwidth - 2, cellheight - 2 });
		}
		else
		{
			dc.DrawRectangle({ tp.x * cellwidth, tp.y * cellheight, cellwidth, cellheight });
		}
	}
	if (IsSelectionValid())
	{
		const auto tp = GetSelection();
		dc.SetBrush(*wxTRANSPARENT_BRUSH);
		dc.SetPen(*m_selected_border_pen);
		dc.DrawRectangle({ tp.x * cellwidth, tp.y * cellheight, cellwidth, cellheight });
	}
}

void Map2DEditor::InitialiseBrushesAndPens()
{
	m_alpha_brush = std::make_unique<wxBrush>();
	m_stipple = std::make_unique<wxBitmap>(6, 6);
	std::unique_ptr<wxMemoryDC> imagememDC(new wxMemoryDC());
	imagememDC->SelectObject(*m_stipple);
	imagememDC->SetBackground(*wxGREY_BRUSH);
	imagememDC->Clear();
	imagememDC->SetBrush(*wxLIGHT_GREY_BRUSH);
	imagememDC->SetPen(*wxTRANSPARENT_PEN);
	imagememDC->DrawRectangle(0, 0, 3, 3);
	imagememDC->DrawRectangle(3, 3, 5, 5);
	imagememDC->SelectObject(wxNullBitmap);
	m_alpha_brush->SetStyle(wxBRUSHSTYLE_STIPPLE_MASK);
	m_alpha_brush->SetStipple(*m_stipple);
	m_border_pen = std::make_unique<wxPen>(*wxMEDIUM_GREY_PEN);
	m_selected_border_pen =std::make_unique<wxPen>(*wxRED_PEN);
	m_highlighted_border_pen = std::make_unique<wxPen>(*wxBLUE_PEN);
}

void Map2DEditor::ForceRedraw()
{
	m_float_bmp.reset();
	m_drawtile_bmp = wxNullBitmap;
	m_dirty_cells.clear();
	m_tiles_bmp_dirty = true;
	wxVarHScrollHelper::RefreshAll();
	wxVarVScrollHelper::RefreshAll();
}

std::shared_ptr<Palette> Map2DEditor::GetSelectedPalette()
{
	return m_active_palette ? m_active_palette->GetData() : nullptr;
}

Map2DEditor::TilePosition Map2DEditor::ToPosition(int index) const
{
	if (index < 0 || !GetTilemapWidth()) return { -1, -1 };
	TilePosition tp{ index % GetTilemapWidth(), index / GetTilemapWidth() };
	if (IsPositionValid(tp) == false)
	{
		tp.x = -1;
		tp.y = -1;
	}
	return tp;
}

int Map2DEditor::ToIndex(const TilePosition& tp) const
{
	if (IsPositionValid(tp))
	{
		return tp.x + tp.y * GetTilemapWidth();
	}
	return -1;
}

int Map2DEditor::ConvertXYToTileIdx(const wxPoint& point) const
{
	return ToIndex(ConvertXYToTilePos(point));
}

Map2DEditor::TilePosition Map2DEditor::ConvertXYToTilePos(const wxPoint& point) const
{
	const wxPoint cell = RawCellFromPoint(point);
	TilePosition tp{ cell.x, cell.y };
	if (!IsPositionValid(tp))
	{
		tp.x = -1;
		tp.y = -1;
	}
	return tp;
}

void Map2DEditor::SelectTile(const TilePosition& tp)
{
	int tile = ToIndex(tp);
	if (tile != m_selectedtile)
	{
		const int old = m_selectedtile;
		m_selectedtile = tile;
		// Fired after the update so handlers reading the selection see the new one. The
		// frame reacts by making the selected cell's tile the draw tile.
		FireEvent(EVT_MAP_SELECT, std::to_string(m_selectedtile));
		RefreshMapTile(old);
		RefreshMapTile(tile);
	}
}

bool Map2DEditor::HandleKeyDown(int key, int modifiers)
{
	if (!m_map) return false;
	if (m_sel_drag != SelDrag::None && key != WXK_ESCAPE) return true;
	// Esc abandons an in-progress shape drag or pencil stroke.
	if (m_shape_active && (key == WXK_ESCAPE))
	{
		CancelShapeDrag();
		return true;
	}
	if (m_stroke_active && (key == WXK_ESCAPE))
	{
		CancelStroke();
		return true;
	}
	const bool ctrl = (modifiers == wxMOD_CONTROL);
	// The H/V/P attribute keys work in more than box-select mode; unhandled combinations
	// fall through to the frame. E is a full alias for vflip: Ctrl+V stays paste, so the
	// tristate variant is only reachable as Ctrl+E.
	switch (key)
	{
	case 'h':
	case 'H':
		if (HandleAttributeKey(TileAttributes::Attribute::ATTR_HFLIP, modifiers))
		{
			return true;
		}
		break;
	case 'v':
	case 'V':
		if (!ctrl && HandleAttributeKey(TileAttributes::Attribute::ATTR_VFLIP, modifiers))
		{
			return true;
		}
		break;
	case 'e':
	case 'E':
		if (HandleAttributeKey(TileAttributes::Attribute::ATTR_VFLIP, modifiers))
		{
			return true;
		}
		break;
	case 'p':
	case 'P':
		if (HandleAttributeKey(TileAttributes::Attribute::ATTR_PRIORITY, modifiers))
		{
			return true;
		}
		break;
	default:
		break;
	}
	if (m_mode != Mode::BOX_SELECT)
	{
		return false;
	}
	switch (key)
	{
	case WXK_RETURN:
	case WXK_NUMPAD_ENTER:
		if (!m_sel_floating) return false;
		ConfirmBoxFloating();
		return true;
	case WXK_ESCAPE:
		return CancelActiveBoxOp();
	case WXK_DELETE:
		if ((modifiers == 0) && HasBoxSelection() && !m_sel_floating)
		{
			ClearBoxCells();
			return true;
		}
		return false;
	case 'c':
	case 'C':
		if (ctrl)
		{
			CopyBoxSelection();
			return true;
		}
		return false;
	case 'x':
	case 'X':
		if (ctrl)
		{
			CutBoxSelection();
			return true;
		}
		return false;
	case 'v':
	case 'V':
		if (ctrl)
		{
			PasteBoxCells();
			return true;
		}
		return false;
	case 'a':
	case 'A':
		if (ctrl)
		{
			SelectAllBoxCells();
			return true;
		}
		return false;
	// With a selection, +/- shifts every selected tile ID (+/-10 with Shift, +/-100 with
	// Ctrl); without one the keys fall through to the frame's draw-tile cycling.
	case '+':
	case '=':
	case WXK_NUMPAD_ADD:
		if (HasBoxSelection())
		{
			AdjustBoxTileIds((modifiers & wxMOD_CONTROL) ? 100 : ((modifiers & wxMOD_SHIFT) ? 10 : 1));
			return true;
		}
		return false;
	case '-':
	case '_':
	case WXK_NUMPAD_SUBTRACT:
		if (HasBoxSelection())
		{
			AdjustBoxTileIds((modifiers & wxMOD_CONTROL) ? -100 : ((modifiers & wxMOD_SHIFT) ? -10 : -1));
			return true;
		}
		return false;
	default:
		return false;
	}
}

bool Map2DEditor::HandleAttributeKey(TileAttributes::Attribute attr, int modifiers)
{
	const bool plain = (modifiers == 0);
	const bool ctrl = (modifiers == wxMOD_CONTROL);
	const bool alt = (modifiers == wxMOD_ALT);
	if ((m_mode == Mode::BOX_SELECT) && HasBoxSelection())
	{
		// Plain = full flip (invert + mirrored layout), Ctrl = tristate set/clear in
		// place, Alt = invert every cell's own bit.
		if (plain)
		{
			ToggleBoxAttribute(attr, AttrToggleMode::FlipMirror);
			return true;
		}
		if (ctrl)
		{
			ToggleBoxAttribute(attr, AttrToggleMode::TriState);
			return true;
		}
		if (alt)
		{
			ToggleBoxAttribute(attr, AttrToggleMode::Toggle);
			return true;
		}
		return false;
	}
	if (IsDrawMode(m_mode) && plain)
	{
		// In the draw modes the keys flip the draw tile itself.
		Tile t = m_drawtile;
		t.Attributes().toggleAttribute(attr);
		SetDrawTile(t);
		return true;
	}
	if ((m_mode == Mode::SELECT) && plain && IsSelectionValid())
	{
		Tile t = GetSelectedTile();
		t.Attributes().toggleAttribute(attr);
		SetSelectedTile(t);
		return true;
	}
	return false;
}

void Map2DEditor::AdjustBoxTileIds(int delta)
{
	if (!HasBoxSelection())
	{
		return;
	}
	const auto adjust = [&](Tile t)
	{
		t.SetIndex(static_cast<uint16_t>(((t.GetIndex() + delta) % 2048 + 2048) % 2048));
		return t;
	};
	if (m_sel_floating)
	{
		for (auto& t : m_float_tiles)
		{
			t = adjust(t);
		}
		m_float_bmp.reset();
		RefreshBoxRect(m_sel_rect);
		return;
	}
	auto snapshot = Tilemap2D(*m_map);
	bool changed = false;
	for (int y = 0; y < m_sel_rect.height; ++y)
	{
		for (int x = 0; x < m_sel_rect.width; ++x)
		{
			const auto t = adjust(m_map->GetTile(m_sel_rect.x + x, m_sel_rect.y + y));
			if (m_map->GetTile(m_sel_rect.x + x, m_sel_rect.y + y) != t)
			{
				SetCell(t, m_sel_rect.x + x, m_sel_rect.y + y);
				changed = true;
			}
		}
	}
	if (changed)
	{
		PushUndoState(std::move(snapshot));
		RefreshBoxRect(m_sel_rect);
		FireEvent(EVT_MAP_CHANGE, "");
	}
}

bool Map2DEditor::HasBoxSelection() const
{
	return (m_sel_rect.width > 0) && (m_sel_rect.height > 0);
}

wxPoint Map2DEditor::RawCellFromPoint(const wxPoint& point) const
{
	if (!m_tileset) return { -1, -1 };
	const int cw = m_tileset->GetTileWidth() * m_pixelsize;
	const int ch = m_tileset->GetTileHeight() * m_pixelsize;
	if (cw <= 0 || ch <= 0) return { -1, -1 };
	return { static_cast<int>(GetVisibleColumnsBegin()) + static_cast<int>(std::floor(double(point.x) / cw)),
	         static_cast<int>(GetVisibleRowsBegin()) + static_cast<int>(std::floor(double(point.y) / ch)) };
}

void Map2DEditor::BeginBoxAction(int cx, int cy)
{
	if (m_map == nullptr)
	{
		return;
	}
	const int w = GetTilemapWidth();
	const int h = GetTilemapHeight();
	if (HasBoxSelection() && m_sel_rect.Contains(wxPoint(cx, cy)))
	{
		m_sel_anchor = wxPoint(cx - m_sel_rect.x, cy - m_sel_rect.y);
		m_sel_op_changed = false;
		if (m_sel_floating)
		{
			// Dragging a pending paste just moves the float; it stays unconfirmed.
			m_sel_drag = SelDrag::Move;
		}
		else
		{
			m_sel_snapshot = std::make_unique<Tilemap2D>(*m_map);
			if (wxGetKeyState(WXK_CONTROL))
			{
				m_sel_drag = SelDrag::Stamp;
			}
			else if (wxGetKeyState(WXK_SHIFT))
			{
				m_sel_drag = SelDrag::Duplicate;
			}
			else
			{
				m_sel_drag = SelDrag::Move;
			}
			LiftBoxSelection(m_sel_drag == SelDrag::Move);
		}
		CaptureMouse();
	}
	else
	{
		// Clicking outside confirms a pending paste, clears the selection and starts a
		// fresh marquee from here.
		ClearBoxSelection();
		if ((cx >= 0) && (cy >= 0) && (cx < w) && (cy < h))
		{
			m_sel_drag = SelDrag::Marquee;
			m_sel_anchor = wxPoint(cx, cy);
			m_sel_rect = wxRect(cx, cy, 1, 1);
			RefreshBoxRect(m_sel_rect);
			CaptureMouse();
		}
	}
}

void Map2DEditor::UpdateBoxDrag(int cx, int cy)
{
	const int w = GetTilemapWidth();
	const int h = GetTilemapHeight();
	switch (m_sel_drag)
	{
	case SelDrag::Marquee:
	{
		const int px = std::clamp(cx, 0, w - 1);
		const int py = std::clamp(cy, 0, h - 1);
		const wxRect next(wxPoint(std::min(m_sel_anchor.x, px), std::min(m_sel_anchor.y, py)),
		                  wxSize(std::abs(px - m_sel_anchor.x) + 1, std::abs(py - m_sel_anchor.y) + 1));
		if (next != m_sel_rect)
		{
			RefreshBoxRect(m_sel_rect);
			m_sel_rect = next;
			RefreshBoxRect(m_sel_rect);
		}
		break;
	}
	case SelDrag::Move:
	case SelDrag::Duplicate:
	case SelDrag::Stamp:
	{
		wxPoint tl(cx - m_sel_anchor.x, cy - m_sel_anchor.y);
		tl.x = std::clamp(tl.x, 0, w - m_sel_rect.width);
		tl.y = std::clamp(tl.y, 0, h - m_sel_rect.height);
		if (tl != m_sel_rect.GetTopLeft())
		{
			RefreshBoxRect(m_sel_rect);
			m_sel_rect.x = tl.x;
			m_sel_rect.y = tl.y;
			if (m_sel_drag == SelDrag::Stamp)
			{
				// Continuous duplication: every step leaves a copy on the map.
				m_sel_op_changed |= StampBoxFloating();
			}
			RefreshBoxRect(m_sel_rect);
		}
		break;
	}
	default:
		break;
	}
}

void Map2DEditor::FinishBoxDrag()
{
	if (HasCapture())
	{
		ReleaseMouse();
	}
	if ((m_sel_drag == SelDrag::Move) || (m_sel_drag == SelDrag::Duplicate) ||
	    (m_sel_drag == SelDrag::Stamp))
	{
		if (!m_sel_from_paste)
		{
			if (m_sel_drag != SelDrag::Stamp)
			{
				m_sel_op_changed |= StampBoxFloating();
			}
			m_sel_floating = false;
			m_float_bmp.reset();
			// A drag that ends where it started leaves the map untouched (erase and
			// re-stamp cancel out); comparing avoids a junk undo entry for that case.
			bool push = false;
			if (m_sel_snapshot && m_sel_op_changed)
			{
				push = !(*m_map == *m_sel_snapshot);
			}
			if (push)
			{
				PushUndoState(std::move(*m_sel_snapshot));
				FireEvent(EVT_MAP_CHANGE, "");
			}
			RefreshBoxRect(m_sel_rect);
		}
	}
	m_sel_drag = SelDrag::None;
	m_sel_snapshot.reset();
	m_sel_op_changed = false;
}

void Map2DEditor::CancelBoxDrag()
{
	if (HasCapture())
	{
		ReleaseMouse();
	}
	switch (m_sel_drag)
	{
	case SelDrag::Marquee:
	{
		const wxRect old = m_sel_rect;
		m_sel_rect = wxRect();
		RefreshBoxRect(old);
		break;
	}
	case SelDrag::Move:
	case SelDrag::Duplicate:
	case SelDrag::Stamp:
		if (m_sel_from_paste)
		{
			// Cancelling mid-drag drops the pending paste entirely.
			DiscardBoxFloating();
			const wxRect old = m_sel_rect;
			m_sel_rect = wxRect();
			RefreshBoxRect(old);
		}
		else if (m_sel_snapshot)
		{
			// Puts the map back exactly as it was before the lift.
			m_sel_floating = false;
			m_float_bmp.reset();
			RestoreHistoryState(std::move(*m_sel_snapshot));
		}
		break;
	default:
		break;
	}
	m_sel_drag = SelDrag::None;
	m_sel_snapshot.reset();
	m_sel_op_changed = false;
}

bool Map2DEditor::CancelActiveBoxOp()
{
	if (m_sel_drag != SelDrag::None)
	{
		CancelBoxDrag();
		return true;
	}
	if (m_sel_floating)
	{
		// Esc cancels a pending paste outright rather than confirming it.
		DiscardBoxFloating();
		const wxRect old = m_sel_rect;
		m_sel_rect = wxRect();
		RefreshBoxRect(old);
		return true;
	}
	if (HasBoxSelection())
	{
		const wxRect old = m_sel_rect;
		m_sel_rect = wxRect();
		RefreshBoxRect(old);
		return true;
	}
	return false;
}

void Map2DEditor::ClearBoxSelection()
{
	ConfirmBoxFloating();
	if (HasBoxSelection())
	{
		const wxRect old = m_sel_rect;
		m_sel_rect = wxRect();
		RefreshBoxRect(old);
	}
}

void Map2DEditor::ConfirmBoxFloating()
{
	if (!m_sel_floating)
	{
		return;
	}
	auto snapshot = Tilemap2D(*m_map);
	const bool changed = StampBoxFloating();
	m_sel_floating = false;
	m_sel_from_paste = false;
	m_float_bmp.reset();
	if (changed)
	{
		PushUndoState(std::move(snapshot));
		FireEvent(EVT_MAP_CHANGE, "");
	}
	RefreshBoxRect(m_sel_rect);
}

void Map2DEditor::DiscardBoxFloating()
{
	if (!m_sel_floating)
	{
		return;
	}
	m_sel_floating = false;
	m_sel_from_paste = false;
	m_float_bmp.reset();
	m_float_tiles.clear();
	RefreshBoxRect(m_sel_rect);
}

void Map2DEditor::LiftBoxSelection(bool erase_source)
{
	m_float_tiles = ReadBoxRect(m_sel_rect);
	if (erase_source)
	{
		bool changed = false;
		for (int y = 0; y < m_sel_rect.height; ++y)
		{
			for (int x = 0; x < m_sel_rect.width; ++x)
			{
				if (m_map->GetTile(m_sel_rect.x + x, m_sel_rect.y + y) != Tile())
				{
					SetCell(Tile(), m_sel_rect.x + x, m_sel_rect.y + y);
					changed = true;
				}
			}
		}
		if (changed)
		{

			RefreshBoxRect(m_sel_rect);
			m_sel_op_changed = true;
		}
	}
	m_sel_floating = true;
	m_sel_from_paste = false;
	m_float_bmp.reset();
	RefreshBoxRect(m_sel_rect);
}

bool Map2DEditor::StampBoxFloating()
{
	if (m_float_tiles.size() !=
	    static_cast<std::size_t>(m_sel_rect.width) * static_cast<std::size_t>(m_sel_rect.height))
	{
		return false;
	}
	bool changed = false;
	for (int y = 0; y < m_sel_rect.height; ++y)
	{
		for (int x = 0; x < m_sel_rect.width; ++x)
		{
			const Tile& t = m_float_tiles[x + y * m_sel_rect.width];
			if (m_map->GetTile(m_sel_rect.x + x, m_sel_rect.y + y) != t)
			{
				SetCell(t, m_sel_rect.x + x, m_sel_rect.y + y);
				changed = true;
			}
		}
	}
	if (changed)
	{
		RefreshBoxRect(m_sel_rect);
	}
	return changed;
}

void Map2DEditor::RenderBoxFloatBitmap()
{
	m_float_bmp.reset();
	if (!m_tileset || !GetSelectedPalette() || !GetSelectedPalette()->ColourInRange(15) ||
	    !CanResize(m_sel_rect.width, m_sel_rect.height) ||
	    m_float_tiles.size() != static_cast<size_t>(m_sel_rect.width) * m_sel_rect.height)
		return;
	const int tw = static_cast<int>(m_tileset->GetTileWidth());
	const int th = static_cast<int>(m_tileset->GetTileHeight());
	ImageBufferWx buf(m_sel_rect.width * tw, m_sel_rect.height * th);
	for (int y = 0; y < m_sel_rect.height; ++y)
	{
		for (int x = 0; x < m_sel_rect.width; ++x)
		{
			const auto& tile = m_float_tiles[x + y * m_sel_rect.width];
			if (tile.GetIndex() < m_tileset->GetTileCount())
				buf.InsertTile(x * tw, y * th, 0, tile, *m_tileset, false);
		}
	}
	m_float_bmp = std::make_unique<wxBitmap>(buf.MakeImage({ GetSelectedPalette() }, true));
}

void Map2DEditor::ClearBoxCells()
{
	if (!HasBoxSelection() || m_sel_floating)
	{
		return;
	}
	auto snapshot = Tilemap2D(*m_map);
	bool changed = false;
	for (int y = 0; y < m_sel_rect.height; ++y)
	{
		for (int x = 0; x < m_sel_rect.width; ++x)
		{
			if (m_map->GetTile(m_sel_rect.x + x, m_sel_rect.y + y) != Tile())
			{
				SetCell(Tile(), m_sel_rect.x + x, m_sel_rect.y + y);
				changed = true;
			}
		}
	}
	if (changed)
	{
		PushUndoState(std::move(snapshot));
		RefreshBoxRect(m_sel_rect);
		FireEvent(EVT_MAP_CHANGE, "");
	}
}

void Map2DEditor::ToggleBoxAttribute(TileAttributes::Attribute attr, AttrToggleMode toggle_mode)
{
	if (!HasBoxSelection())
	{
		return;
	}
	const int w = m_sel_rect.width;
	const int h = m_sel_rect.height;
	// In FlipMirror mode H/V flips mirror the block's cell layout too, so the result reads
	// as a true mirror image of the selection; priority has no spatial meaning and leaves
	// positions alone, as do the other toggle modes.
	const bool mirror_x = (toggle_mode == AttrToggleMode::FlipMirror) &&
		(attr == TileAttributes::Attribute::ATTR_HFLIP);
	const bool mirror_y = (toggle_mode == AttrToggleMode::FlipMirror) &&
		(attr == TileAttributes::Attribute::ATTR_VFLIP);
	const auto transform = [&](const std::vector<Tile>& src)
	{
		// Tristate: if any cell lacks the bit, set it everywhere; only clear once all
		// have it. Toggle mode instead inverts each cell's own bit.
		bool all_set = true;
		for (const auto& t : src)
		{
			all_set = all_set && t.Attributes().getAttribute(attr);
		}
		std::vector<Tile> out(src.size());
		for (int y = 0; y < h; ++y)
		{
			for (int x = 0; x < w; ++x)
			{
				const int sx = mirror_x ? (w - 1 - x) : x;
				const int sy = mirror_y ? (h - 1 - y) : y;
				Tile t = src[sx + sy * w];
				if (mirror_x || mirror_y || toggle_mode == AttrToggleMode::Toggle)
				{
					t.Attributes().toggleAttribute(attr);
				}
				else if (all_set)
				{
					t.Attributes().clearAttribute(attr);
				}
				else
				{
					t.Attributes().setAttribute(attr);
				}
				out[x + y * w] = t;
			}
		}
		return out;
	};
	if (m_sel_floating)
	{
		m_float_tiles = transform(m_float_tiles);
		m_float_bmp.reset();
		RefreshBoxRect(m_sel_rect);
		return;
	}
	auto snapshot = Tilemap2D(*m_map);
	const auto result = transform(ReadBoxRect(m_sel_rect));
	bool changed = false;
	for (int y = 0; y < h; ++y)
	{
		for (int x = 0; x < w; ++x)
		{
			const Tile& t = result[x + y * w];
			if (m_map->GetTile(m_sel_rect.x + x, m_sel_rect.y + y) != t)
			{
				SetCell(t, m_sel_rect.x + x, m_sel_rect.y + y);
				changed = true;
			}
		}
	}
	if (changed)
	{
		PushUndoState(std::move(snapshot));
		RefreshBoxRect(m_sel_rect);
		FireEvent(EVT_MAP_CHANGE, "");
	}
}

void Map2DEditor::CopyBoxSelection()
{
	if (!HasBoxSelection())
	{
		return;
	}
	m_cell_clipboard.rect = m_sel_rect;
	m_cell_clipboard.tiles = m_sel_floating ? m_float_tiles : ReadBoxRect(m_sel_rect);
}

void Map2DEditor::CutBoxSelection()
{
	if (!HasBoxSelection())
	{
		return;
	}
	CopyBoxSelection();
	if (m_sel_floating)
	{
		// Cutting a pending paste just removes the float; the map never had it.
		DiscardBoxFloating();
	}
	else
	{
		ClearBoxCells();
	}
}

void Map2DEditor::PasteBoxCells()
{
	if (m_cell_clipboard.tiles.empty())
	{
		return;
	}
	wxRect r = m_cell_clipboard.rect;
	// Do not discard the current selection when a clipboard from another map cannot fit.
	if ((r.width > GetTilemapWidth()) || (r.height > GetTilemapHeight()))
	{
		return;
	}
	ClearBoxSelection();
	r.x = std::clamp(r.x, 0, GetTilemapWidth() - r.width);
	r.y = std::clamp(r.y, 0, GetTilemapHeight() - r.height);
	m_sel_rect = r;
	m_float_tiles = m_cell_clipboard.tiles;
	m_sel_floating = true;
	m_sel_from_paste = true;
	m_float_bmp.reset();
	RefreshBoxRect(m_sel_rect);
}

void Map2DEditor::SelectAllBoxCells()
{
	if (m_map == nullptr)
	{
		return;
	}
	ClearBoxSelection();
	m_sel_rect = wxRect(0, 0, GetTilemapWidth(), GetTilemapHeight());
	RefreshBoxRect(m_sel_rect);
}

std::vector<Tile> Map2DEditor::ReadBoxRect(const wxRect& rect) const
{
	std::vector<Tile> out;
	out.reserve(static_cast<std::size_t>(rect.width) * static_cast<std::size_t>(rect.height));
	for (int y = 0; y < rect.height; ++y)
	{
		for (int x = 0; x < rect.width; ++x)
		{
			out.push_back(m_map->GetTile(rect.x + x, rect.y + y));
		}
	}
	return out;
}

void Map2DEditor::RefreshBoxRect(const wxRect& rect)
{
	if ((rect.width <= 0) || (rect.height <= 0) || !m_tileset)
	{
		return;
	}
	const int cw = m_tileset->GetTileWidth() * m_pixelsize;
	const int ch = m_tileset->GetTileHeight() * m_pixelsize;
	wxRect r((rect.x - static_cast<int>(GetVisibleColumnsBegin())) * cw,
	         (rect.y - static_cast<int>(GetVisibleRowsBegin())) * ch,
	         rect.width * cw + 1, rect.height * ch + 1);
	r.Inflate(2, 2);
	RefreshRect(r);
}

void Map2DEditor::DrawBoxSelection(wxDC& dc, const wxRect& cells)
{
	if (!HasBoxSelection() || !wxRect(m_sel_rect).Inflate(1).Intersects(cells))
	{
		return;
	}
	const int tw = static_cast<int>(m_tileset->GetTileWidth());
	const int th = static_cast<int>(m_tileset->GetTileHeight());
	const int cw = tw * m_pixelsize;
	const int ch = th * m_pixelsize;
	const bool drawFloat = m_sel_floating && cells.Intersects(m_sel_rect);
	if (drawFloat && !m_float_bmp) RenderBoxFloatBitmap();
	if (drawFloat && m_float_bmp && m_float_bmp->IsOk())
	{
		// Transparent pixels replace the destination just as they do when stamped.
		dc.SetPen(*wxTRANSPARENT_PEN);
		dc.SetBrush(m_enablealpha ? *m_alpha_brush : *wxBLACK_BRUSH);
		const auto visible = cells.Intersect(m_sel_rect);
		dc.DrawRectangle(visible.x * cw, visible.y * ch, visible.width * cw, visible.height * ch);
		wxMemoryDC mem(*m_float_bmp);
		dc.StretchBlit(visible.x * cw, visible.y * ch, visible.width * cw, visible.height * ch,
		               &mem, (visible.x - m_sel_rect.x) * tw, (visible.y - m_sel_rect.y) * th,
		               visible.width * tw, visible.height * th, wxCOPY, true);
		mem.SelectObject(wxNullBitmap);
	}
	// White underlay + black dashes stays visible over any artwork.
	dc.SetBrush(*wxTRANSPARENT_BRUSH);
	dc.SetPen(*wxWHITE_PEN);
	dc.DrawRectangle(m_sel_rect.x * cw, m_sel_rect.y * ch,
	                 m_sel_rect.width * cw + 1, m_sel_rect.height * ch + 1);
	dc.SetPen(wxPen(*wxBLACK, 1, wxPENSTYLE_SHORT_DASH));
	dc.DrawRectangle(m_sel_rect.x * cw, m_sel_rect.y * ch,
	                 m_sel_rect.width * cw + 1, m_sel_rect.height * ch + 1);
}

void Map2DEditor::ResetBoxSelectionState()
{
	if (HasCapture()) ReleaseMouse();
	m_sel_rect = wxRect();
	m_sel_drag = SelDrag::None;
	m_sel_floating = false;
	m_sel_from_paste = false;
	m_sel_op_changed = false;
	m_sel_snapshot.reset();
	m_float_bmp.reset();
	m_float_tiles.clear();
	// The clipboard survives switching maps within one project.
	m_shape_active = false;
	m_stroke_active = false;
	m_stroke_snapshot.reset();
}

void Map2DEditor::BeginShapeDrag(int cx, int cy)
{
	// Shapes must start on the map; the drag itself may then wander outside and clamp.
	if ((m_map == nullptr) || !IsPositionValid({ cx, cy }))
	{
		return;
	}
	m_shape_active = true;
	m_shape_anchor = wxPoint(cx, cy);
	m_shape_current = m_shape_anchor;
	CaptureMouse();
	RefreshShapeRect();
}

void Map2DEditor::UpdateShapeDrag(int cx, int cy)
{
	const wxPoint next(std::clamp(cx, 0, GetTilemapWidth() - 1),
	                   std::clamp(cy, 0, GetTilemapHeight() - 1));
	if (next != m_shape_current)
	{
		RefreshShapeRect();
		m_shape_current = next;
		RefreshShapeRect();
	}
}

void Map2DEditor::CommitShapeDrag()
{
	if (HasCapture())
	{
		ReleaseMouse();
	}
	if (!m_shape_active)
	{
		return;
	}
	m_shape_active = false;
	auto snapshot = Tilemap2D(*m_map);
	bool changed = false;
	for (const auto& pt : MakeShapeCells())
	{
		if (IsPositionValid({ pt.x, pt.y }) && (m_map->GetTile(pt.x, pt.y) != m_drawtile))
		{
			SetCell(m_drawtile, pt.x, pt.y);
			changed = true;
		}
	}
	if (changed)
	{
		PushUndoState(std::move(snapshot));
		FireEvent(EVT_MAP_CHANGE, "");
	}
	// Repaint regardless, to clear the preview overlay.
	RefreshShapeRect();
}

void Map2DEditor::CancelShapeDrag()
{
	if (HasCapture())
	{
		ReleaseMouse();
	}
	if (!m_shape_active)
	{
		return;
	}
	m_shape_active = false;
	RefreshShapeRect();
}

std::vector<wxPoint> Map2DEditor::MakeShapeCells() const
{
	ShapeTool tool = ShapeTool::Line;
	switch (m_mode)
	{
	case Mode::LINE:              tool = ShapeTool::Line;             break;
	case Mode::RECTANGLE_OUTLINE: tool = ShapeTool::RectangleOutline; break;
	case Mode::RECTANGLE_FILLED:  tool = ShapeTool::RectangleFilled;  break;
	case Mode::CIRCLE_OUTLINE:    tool = ShapeTool::CircleOutline;    break;
	case Mode::CIRCLE_FILLED:     tool = ShapeTool::CircleFilled;     break;
	default:
		return {};
	}
	return MakeShapeToolPoints(tool, m_shape_anchor, m_shape_current);
}

void Map2DEditor::RefreshShapeRect()
{
	// Every shape lies within the drag's bounding rectangle, so that is all that repaints.
	RefreshBoxRect(wxRect(wxPoint(std::min(m_shape_anchor.x, m_shape_current.x),
	                              std::min(m_shape_anchor.y, m_shape_current.y)),
	                      wxSize(std::abs(m_shape_current.x - m_shape_anchor.x) + 1,
	                             std::abs(m_shape_current.y - m_shape_anchor.y) + 1)));
}

void Map2DEditor::DrawShapePreview(wxDC& dc, const wxRect& cells)
{
	if (!m_shape_active || m_drawtile.GetIndex() >= m_tileset->GetTileCount())
	{
		return;
	}
	const int tw = static_cast<int>(m_tileset->GetTileWidth());
	const int th = static_cast<int>(m_tileset->GetTileHeight());
	const int cw = tw * m_pixelsize;
	const int ch = th * m_pixelsize;
	auto bmp = DrawTileBitmap();
	wxMemoryDC tdc(bmp);
	dc.SetPen(*wxTRANSPARENT_PEN);
	for (const auto& pt : MakeShapeCells())
	{
		if (!cells.Contains(pt))
		{
			continue;
		}
		// Backdrop first, so the tile's transparent pixels show the checkerboard rather
		// than the map cell underneath.
		dc.SetBrush(m_enablealpha ? *m_alpha_brush : *wxBLACK_BRUSH);
		dc.DrawRectangle(pt.x * cw, pt.y * ch, cw, ch);
		dc.StretchBlit({ pt.x * cw, pt.y * ch }, { cw, ch }, &tdc, { 0, 0 }, { tw, th },
			wxCOPY, true, { 0, 0 });
	}
	tdc.SelectObject(wxNullBitmap);
}

void Map2DEditor::FloodFillAt(int cx, int cy)
{
	if ((m_map == nullptr) || !IsPositionValid({ cx, cy }))
	{
		return;
	}
	const Tile target = m_map->GetTile(cx, cy);
	if (target == m_drawtile)
	{
		return;
	}
	auto snapshot = Tilemap2D(*m_map);
	wxRect changed(cx, cy, 1, 1);
	// Painted cells no longer match the target, which doubles as the visited check.
	std::vector<wxPoint> stack{ { cx, cy } };
	while (!stack.empty())
	{
		const wxPoint p = stack.back();
		stack.pop_back();
		if (!IsPositionValid({ p.x, p.y }) || (m_map->GetTile(p.x, p.y) != target))
		{
			continue;
		}
		SetCell(m_drawtile, p.x, p.y);
		changed.Union(wxRect(p, wxSize(1, 1)));
		stack.push_back({ p.x + 1, p.y });
		stack.push_back({ p.x - 1, p.y });
		stack.push_back({ p.x, p.y + 1 });
		stack.push_back({ p.x, p.y - 1 });
	}
	PushUndoState(std::move(snapshot));
	RefreshBoxRect(changed);
	FireEvent(EVT_MAP_CHANGE, "");
}

void Map2DEditor::BeginStroke(int cx, int cy)
{
	// Strokes must start on the map; the drag itself may then wander outside and clamp.
	if ((m_map == nullptr) || !IsPositionValid({ cx, cy }))
	{
		return;
	}
	m_stroke_active = true;
	m_stroke_snapshot.reset();
	m_stroke_last = wxPoint(cx, cy);
	CaptureMouse();
	if (m_map->GetTile(cx, cy) != m_drawtile)
	{
		m_stroke_snapshot = std::make_unique<Tilemap2D>(*m_map);
		SetCell(m_drawtile, cx, cy);
		RefreshMapTile(cx + cy * GetTilemapWidth(), false);
	}
}

void Map2DEditor::StrokeTo(int cx, int cy)
{
	const wxPoint next(std::clamp(cx, 0, GetTilemapWidth() - 1),
	                   std::clamp(cy, 0, GetTilemapHeight() - 1));
	if (next == m_stroke_last)
	{
		return;
	}
	// Mouse moves arrive coalesced, so consecutive samples can be several cells apart;
	// joining them with a line keeps fast strokes continuous, as in the pixel editors.
	PlotShapeLine(m_stroke_last, next, [&](int px, int py)
	{
		if (IsPositionValid({ px, py }) && (m_map->GetTile(px, py) != m_drawtile))
		{
			if (!m_stroke_snapshot) m_stroke_snapshot = std::make_unique<Tilemap2D>(*m_map);
			SetCell(m_drawtile, px, py);
			RefreshMapTile(px + py * GetTilemapWidth(), false);
		}
	});
	m_stroke_last = next;
}

void Map2DEditor::EndStroke()
{
	if (HasCapture())
	{
		ReleaseMouse();
	}
	if (!m_stroke_active)
	{
		return;
	}
	m_stroke_active = false;
	// Repainting cells with the tiles they already held leaves nothing to undo.
	const bool push = m_stroke_snapshot && !(*m_map == *m_stroke_snapshot);
	if (push)
	{
		PushUndoState(std::move(*m_stroke_snapshot));
		FireEvent(EVT_MAP_CHANGE, "");
	}
	m_stroke_snapshot.reset();
}

void Map2DEditor::CancelStroke()
{
	if (HasCapture())
	{
		ReleaseMouse();
	}
	if (!m_stroke_active)
	{
		return;
	}
	m_stroke_active = false;
	if (m_stroke_snapshot)
	{
		// Puts the map back exactly as it was before the stroke started.
		RestoreHistoryState(std::move(*m_stroke_snapshot));
	}
	m_stroke_snapshot.reset();
}

void Map2DEditor::OnDraw(wxDC& dc, const wxRegion& region)
{
	// Same pipeline as the tileset and blockset editors: content renders at native
	// resolution into m_tiles_bmp when data changes, and each paint is one scaled blit of
	// the damaged cells plus overlays, all clipped to the damaged area. The previous
	// design - a zoom-scaled cache filled with per-cell draws - made opening slow.
	dc.SetBackground(wxBrush(wxSystemSettings::GetColour(wxSYS_COLOUR_APPWORKSPACE)));
	if (!m_tileset || !m_tileset->GetTileCount() || !m_map || !GetSelectedPalette() ||
	    !GetSelectedPalette()->ColourInRange(15) || !CanResize(GetTilemapWidth(), GetTilemapHeight()))
	{
		dc.Clear();
		return;
	}
	if (m_tiles_bmp_dirty || !m_tiles_bmp || !m_tiles_bmp->IsOk() ||
	    m_tiles_bmp->GetWidth() != static_cast<int>(m_tileset->GetTileWidth()) * GetTilemapWidth() ||
	    m_tiles_bmp->GetHeight() != static_cast<int>(m_tileset->GetTileHeight()) * GetTilemapHeight())
	{
		RenderTilesBitmap();
	}
	else if (!m_dirty_cells.empty())
	{
		UpdateTilesBitmap();
	}
	if (!m_tiles_bmp || !m_tiles_bmp->IsOk())
	{
		dc.Clear();
		return;
	}

	for (wxRegionIterator it(region); it; ++it)
		DrawRegion(dc, it.GetRect());
}

void Map2DEditor::DrawRegion(wxDC& dc, wxRect damage)
{
	const int tw = static_cast<int>(m_tileset->GetTileWidth());
	const int th = static_cast<int>(m_tileset->GetTileHeight());
	const int cellwidth = tw * m_pixelsize;
	const int cellheight = th * m_pixelsize;
	const int w = static_cast<int>(m_map->GetWidth());
	const int h = static_cast<int>(m_map->GetHeight());
	if ((cellwidth <= 0) || (cellheight <= 0))
	{
		dc.Clear();
		return;
	}

	damage.Offset(GetVisibleColumnsBegin() * cellwidth, GetVisibleRowsBegin() * cellheight);
	wxDCClipper clip(dc, damage);
	dc.Clear();

	const int sx = std::max(static_cast<int>(GetVisibleColumnsBegin()), damage.GetLeft() / cellwidth);
	const int ex = std::min({ static_cast<int>(GetVisibleColumnsEnd()) + 1, w, damage.GetRight() / cellwidth + 1 });
	const int sy = std::max(static_cast<int>(GetVisibleRowsBegin()), damage.GetTop() / cellheight);
	const int ey = std::min({ static_cast<int>(GetVisibleRowsEnd()) + 1, h, damage.GetBottom() / cellheight + 1 });
	if ((ex <= sx) || (ey <= sy))
	{
		return;
	}

	// Checkerboard backdrop in one rectangle - the map is a full rectangle of tiles.
	dc.SetPen(*wxTRANSPARENT_PEN);
	dc.SetBrush(m_enablealpha ? *m_alpha_brush : *wxBLACK_BRUSH);
	dc.DrawRectangle(sx * cellwidth, sy * cellheight, (ex - sx) * cellwidth, (ey - sy) * cellheight);

	// One scaled blit of the damaged cells out of the native-resolution map bitmap.
	wxMemoryDC tiles(*m_tiles_bmp);
	dc.StretchBlit({ sx * cellwidth, sy * cellheight }, { (ex - sx) * cellwidth, (ey - sy) * cellheight },
		&tiles, { sx * tw, sy * th }, { (ex - sx) * tw, (ey - sy) * th },
		wxCOPY, true, { sx * tw, sy * th });
	tiles.SelectObject(wxNullBitmap);

	DrawOverlays(dc, sx, ex, sy, ey);
	DrawSelectionBorders(dc);
	const wxRect cells(sx, sy, ex - sx, ey - sy);
	DrawBoxSelection(dc, cells);
	DrawShapePreview(dc, cells);
}

void Map2DEditor::DrawOverlays(wxDC& dc, int sx, int ex, int sy, int ey)
{
	const int cellwidth = m_tileset->GetTileWidth() * m_pixelsize;
	const int cellheight = m_tileset->GetTileHeight() * m_pixelsize;
	const bool borders = m_enableborders && m_pixelsize > 3;
	const bool preview = IsDrawMode(m_mode) && !m_shape_active && IsHoverValid();
	const auto hover = GetHover();
	if (preview && hover.x >= sx && hover.x < ex && hover.y >= sy && hover.y < ey &&
	    m_map->GetTile(hover.x, hover.y) != m_drawtile)
	{
		const int x = hover.x * cellwidth, y = hover.y * cellheight;
		dc.SetPen(*wxTRANSPARENT_PEN);
		dc.SetBrush(m_enablealpha ? *m_alpha_brush : *wxBLACK_BRUSH);
		dc.DrawRectangle(x, y, cellwidth, cellheight);
		auto bmp = DrawTileBitmap();
		if (bmp.IsOk())
		{
			wxMemoryDC src(bmp);
			dc.StretchBlit({x, y}, {cellwidth, cellheight}, &src, {0, 0}, bmp.GetSize(), wxCOPY, true);
		}
	}
	if (borders)
	{
		dc.SetPen(*m_border_pen);
		for (int x = sx; x <= ex; ++x)
			dc.DrawLine(x * cellwidth, sy * cellheight, x * cellwidth, ey * cellheight + 1);
		for (int y = sy; y <= ey; ++y)
			dc.DrawLine(sx * cellwidth, y * cellheight, ex * cellwidth + 1, y * cellheight);
	}
	if (!m_enabletilenumbers || dc.GetCharHeight() >= cellheight - 2) return;
	dc.SetTextForeground(wxColour(255, 255, 255));
	dc.SetTextBackground(wxColour(150, 150, 150));
	dc.SetBackgroundMode(wxSOLID);
	for (int y = sy; y < ey; ++y)
	{
		for (int x = sx; x < ex; ++x)
		{
			auto t = preview && x == hover.x && y == hover.y ? m_drawtile : m_map->GetTile(x, y);
			auto label = wxString::Format("%03d%c%c%c", t.GetIndex(), t.Attributes().getAttribute(TileAttributes::Attribute::ATTR_HFLIP) ? 'H' : ' ',
				t.Attributes().getAttribute(TileAttributes::Attribute::ATTR_VFLIP) ? 'V' : ' ',
				t.Attributes().getAttribute(TileAttributes::Attribute::ATTR_PRIORITY) ? '!' : ' ');
			auto extent = dc.GetTextExtent(label);
			if ((extent.GetWidth() < cellwidth - 2) && (extent.GetHeight() < cellheight - 2))
			{
				dc.DrawText(label, { x * cellwidth + 2, y * cellheight + 2 });
			}
		}
	}
}

void Map2DEditor::OnPaint(wxPaintEvent& /*evt*/)
{
	const auto region = TilePaint::UpdateRegion(*this);
	wxAutoBufferedPaintDC dc(this);
	PrepareDC(dc);
	OnDraw(dc, region);
}

void Map2DEditor::OnSize(wxSizeEvent& evt)
{
	wxVarHScrollHelper::HandleOnSize(evt);
	wxVarVScrollHelper::HandleOnSize(evt);
	Refresh(false);
	evt.Skip();
}

void Map2DEditor::OnMouseMove(wxMouseEvent& evt)
{
	if (m_sel_drag != SelDrag::None)
	{
		const wxPoint cell = RawCellFromPoint(evt.GetPosition());
		UpdateBoxDrag(cell.x, cell.y);
		evt.Skip();
		return;
	}
	if (m_shape_active)
	{
		const wxPoint cell = RawCellFromPoint(evt.GetPosition());
		UpdateShapeDrag(cell.x, cell.y);
		evt.Skip();
		return;
	}
	if (m_stroke_active)
	{
		// Paint, then fall through so the hover tracking stays current.
		const wxPoint cell = RawCellFromPoint(evt.GetPosition());
		StrokeTo(cell.x, cell.y);
	}
	int sel = ConvertXYToTileIdx(evt.GetPosition());
	if (sel != m_hoveredtile)
	{
		const int old = m_hoveredtile;
		m_hoveredtile = sel;
		FireEvent(EVT_MAP_HOVER, std::to_string(m_hoveredtile));
		RefreshMapTile(old);
		RefreshMapTile(m_hoveredtile);
	}
	evt.Skip();
}

void Map2DEditor::OnMouseLeave(wxMouseEvent& evt)
{
	if ((m_sel_drag != SelDrag::None) || m_shape_active || m_stroke_active)
	{
		// The mouse is captured; the drag continues outside the window.
		evt.Skip();
		return;
	}
	if (m_hoveredtile != -1)
	{
		const int old = m_hoveredtile;
		m_hoveredtile = -1;
		FireEvent(EVT_MAP_HOVER, std::to_string(m_hoveredtile));
		RefreshMapTile(old);
	}
	evt.Skip();
}

void Map2DEditor::OnMouseDown(wxMouseEvent& evt)
{
	// Clicking the canvas takes the keyboard, so Esc and the Ctrl shortcuts work without
	// first having to tab into the window.
	SetFocus();
	if (!m_map || !m_tileset || HasCapture()) return;
	auto sel = ConvertXYToTilePos(evt.GetPosition());
	if (evt.RightDown())
	{
		// Right-click in any draw mode picks up the tile under the cursor.
		if (IsDrawMode(m_mode) && !m_shape_active && !m_stroke_active && IsPositionValid(sel))
		{
			SetDrawTile(m_map->GetTile(sel.x, sel.y));
			FireEvent(EVT_MAP_TILE_PICK, std::to_string(m_drawtile.GetIndex()));
		}
		evt.Skip();
		return;
	}
	switch (m_mode)
	{
	case Mode::SELECT:
		SelectTile(sel);
		break;
	case Mode::PENCIL:
		BeginStroke(sel.x, sel.y);
		break;
	case Mode::BOX_SELECT:
	{
		const wxPoint cell = RawCellFromPoint(evt.GetPosition());
		BeginBoxAction(cell.x, cell.y);
		break;
	}
	case Mode::FILL:
		FloodFillAt(sel.x, sel.y);
		break;
	default:
		if (IsShapeMode(m_mode))
		{
			const wxPoint cell = RawCellFromPoint(evt.GetPosition());
			BeginShapeDrag(cell.x, cell.y);
		}
		break;
	}
	evt.Skip();
}

void Map2DEditor::OnMouseUp(wxMouseEvent& evt)
{
	// The final motion event can be coalesced with button-up.
	if (evt.LeftUp() && !evt.RightIsDown() && HasCapture())
	{
		const auto cell = RawCellFromPoint(evt.GetPosition());
		if (m_sel_drag != SelDrag::None) UpdateBoxDrag(cell.x, cell.y);
		else if (m_shape_active) UpdateShapeDrag(cell.x, cell.y);
		else if (m_stroke_active) StrokeTo(cell.x, cell.y);
	}
	if (evt.LeftUp() && (m_sel_drag != SelDrag::None))
	{
		if (evt.RightIsDown())
		{
			// Releasing the left button with the right still held cancels the operation.
			CancelBoxDrag();
		}
		else
		{
			FinishBoxDrag();
		}
	}
	else if (evt.LeftUp() && m_shape_active)
	{
		if (evt.RightIsDown())
		{
			CancelShapeDrag();
		}
		else
		{
			CommitShapeDrag();
		}
	}
	else if (evt.LeftUp() && m_stroke_active)
	{
		if (evt.RightIsDown())
		{
			CancelStroke();
		}
		else
		{
			EndStroke();
		}
	}
	evt.Skip();
}

void Map2DEditor::OnCaptureLost(wxMouseCaptureLostEvent& /*evt*/)
{
	// A move temporarily erases its source. Restore it before dropping the snapshot.
	if (m_sel_drag != SelDrag::None) CancelBoxDrag();
	if (m_shape_active)
	{
		CancelShapeDrag();
	}
	if (m_stroke_active)
	{
		EndStroke();
	}
}

void Map2DEditor::OnDoubleClick(wxMouseEvent& evt)
{
	if (m_mode == Mode::SELECT)
	{
		const auto cell = ConvertXYToTilePos(evt.GetPosition());
		if (!IsPositionValid(cell)) return;
		SelectTile(cell);
		FireEvent(EVT_MAP_EDIT_REQUEST, std::to_string(GetSelectedTile().GetIndex()));
	}
	else if (IsDrawMode(m_mode))
	{
		// Rapid clicks arrive as a double-click; treat it as another press so quick
		// pencil dabs and shape starts aren't dropped.
		OnMouseDown(evt);
		return;
	}
	evt.Skip();
}

void Map2DEditor::FireEvent(const wxEventType& e, const std::string& data)
{
	wxCommandEvent evt(e);
	evt.SetString(data);
	wxPostEvent(this->GetParent(), evt);
}

bool Map2DEditor::InsertRow(int row)
{
	if (!IsSelectionValid() || row < 0 || !CanResize(GetTilemapWidth(), GetTilemapHeight() + 1) ||
	    row > static_cast<int>(m_map->GetHeight()))
	{
		return false;
	}
	if (m_stroke_active || m_shape_active || m_sel_drag != SelDrag::None) return false;
	ClearBoxSelection();
	PushUndo();
	auto pos = GetSelection();
	m_map->InsertRow(row, GetSelectedTile());
	SetRowColumnCount(m_map->GetHeight(), m_map->GetWidth());
	m_hoveredtile = -1;
	pos.y = std::min(pos.y, GetTilemapHeight() - 1);
	SetSelection(pos);
	RedrawTiles();
	FireEvent(EVT_MAP_CHANGE, "");
	return true;
}

bool Map2DEditor::DeleteRow(int row)
{
	if (!m_map || row < 0 || GetTilemapHeight() <= 1 ||
	    row >= static_cast<int>(m_map->GetHeight()))
	{
		return false;
	}
	if (m_stroke_active || m_shape_active || m_sel_drag != SelDrag::None) return false;
	ClearBoxSelection();
	PushUndo();
	auto pos = GetSelection();
	m_map->DeleteRow(row);
	SetRowColumnCount(m_map->GetHeight(), m_map->GetWidth());
	m_hoveredtile = -1;
	pos.y = std::min(pos.y, GetTilemapHeight() - 1);
	SetSelection(pos);
	RedrawTiles();
	FireEvent(EVT_MAP_CHANGE, "");
	return true;
}

bool Map2DEditor::InsertColumn(int column)
{
	if (!IsSelectionValid() || column < 0 || !CanResize(GetTilemapWidth() + 1, GetTilemapHeight()) ||
	    column > static_cast<int>(m_map->GetWidth()))
	{
		return false;
	}
	if (m_stroke_active || m_shape_active || m_sel_drag != SelDrag::None) return false;
	ClearBoxSelection();
	PushUndo();
	auto pos = GetSelection();
	m_map->InsertColumn(column, GetSelectedTile());
	SetRowColumnCount(m_map->GetHeight(), m_map->GetWidth());
	m_hoveredtile = -1;
	pos.x = std::min(pos.x, GetTilemapWidth() - 1);
	SetSelection(pos);
	RedrawTiles();
	FireEvent(EVT_MAP_CHANGE, "");
	return true;
}

bool Map2DEditor::DeleteColumn(int column)
{
	if (!m_map || column < 0 || GetTilemapWidth() <= 1 ||
	    column >= static_cast<int>(m_map->GetWidth()))
	{
		return false;
	}
	if (m_stroke_active || m_shape_active || m_sel_drag != SelDrag::None) return false;
	ClearBoxSelection();
	PushUndo();
	auto pos = GetSelection();
	m_map->DeleteColumn(column);
	SetRowColumnCount(m_map->GetHeight(), m_map->GetWidth());
	m_hoveredtile = -1;
	pos.x = std::min(pos.x, GetTilemapWidth() - 1);
	SetSelection(pos);
	RedrawTiles();
	FireEvent(EVT_MAP_CHANGE, "");
	return true;
}

