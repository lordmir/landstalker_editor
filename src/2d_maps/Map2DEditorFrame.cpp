#include <2d_maps/Map2DEditorFrame.h>
#include <2d_maps/IndexedMapImport.h>
#include <tileset/TilesetImportDialog.h>
#include <fstream>
#include <iterator>


enum TOOL_IDS
{
	ID_TOGGLE_GRIDLINES = 30000,
	ID_TOGGLE_TILE_NUMBERS,
	ID_TOGGLE_ALPHA,
	ID_INSERT_ROW_BEFORE,
	ID_INSERT_ROW_AFTER,
	ID_DELETE_ROW,
	ID_INSERT_COLUMN_BEFORE,
	ID_INSERT_COLUMN_AFTER,
	ID_DELETE_COLUMN,
	ID_HFLIP_TILE,
	ID_VFLIP_TILE,
	ID_TOGGLE_TILE_PRIORITY,
	ID_SELECT,
	ID_BOX_SELECT,
	ID_PENCIL,
	ID_LINE,
	ID_RECT_FILLED,
	ID_RECT_OUTLINE,
	ID_CIRCLE_FILLED,
	ID_CIRCLE_OUTLINE,
	ID_FILL,
	ID_ZOOM_SLIDER,
	ID_TILESET_TOGGLE_GRIDLINES,
	ID_TILESET_ALPHA,
	ID_TILESET_TILE_NUMBERS,
	ID_TILESET_ZOOM,
	ID_TILESET_SELECT,
	ID_PALETTE_SELECT
};

enum MENU_IDS
{
	ID_FILE_EXPORT_BIN = 20000,
	ID_FILE_EXPORT_CSV,
	ID_FILE_EXPORT_PNG,
	ID_FILE_IMPORT_BIN,
	ID_FILE_IMPORT_CSV,
	ID_FILE_IMPORT_MAP_PNG,
	ID_EDIT,
	ID_EDIT_UNDO,
	ID_EDIT_REDO,
	ID_VIEW,
	ID_VIEW_TOGGLE_GRIDLINES,
	ID_VIEW_TOGGLE_TILE_NOS,
	ID_VIEW_TOGGLE_ALPHA,
	ID_TOOLS,
	ID_TOOLS_TILES,
	ID_TOOLS_TILEMAP_TOOLBAR,
	ID_TOOLS_TILESET_TOOLBAR,
	ID_TOOLS_TOOLS_TOOLBAR
};

wxBEGIN_EVENT_TABLE(Map2DEditorFrame, wxWindow)
EVT_SLIDER(ID_ZOOM_SLIDER, Map2DEditorFrame::OnZoomChange)
EVT_SLIDER(ID_TILESET_ZOOM, Map2DEditorFrame::OnTilesetZoomChange)
EVT_COMMAND(wxID_ANY, EVT_MAP_SELECT, Map2DEditorFrame::OnTileChanged)
EVT_COMMAND(wxID_ANY, EVT_MAP_HOVER, Map2DEditorFrame::OnTileHovered)
EVT_COMMAND(wxID_ANY, EVT_MAP_TILE_PICK, Map2DEditorFrame::OnTilePicked)
EVT_COMMAND(wxID_ANY, EVT_MAP_CHANGE, Map2DEditorFrame::OnMapChanged)
EVT_COMMAND(wxID_ANY, EVT_TILESET_SELECT, Map2DEditorFrame::OnTileSelect)
EVT_COMMAND(wxID_ANY, EVT_TILESET_EDIT_REQUEST, Map2DEditorFrame::OnTileEditRequested)
EVT_COMMAND(wxID_ANY, EVT_MAP_EDIT_REQUEST, Map2DEditorFrame::OnTileEditRequested)
EVT_COMBOBOX(ID_TILESET_SELECT, Map2DEditorFrame::OnTilesetSelect)
EVT_COMBOBOX(ID_PALETTE_SELECT, Map2DEditorFrame::OnPaletteSelect)
wxEND_EVENT_TABLE()

using namespace Landstalker;

Map2DEditorFrame::Map2DEditorFrame(wxWindow* parent, ImageList* imglst)
	: EditorFrame(parent, wxID_ANY, imglst),
	  m_tileset(nullptr),
	  m_mapedit(nullptr),
	  m_zoomslider(nullptr),
	  m_tileset_zoomslider(nullptr),
	  m_tileset_select(nullptr),
	  m_palette_select(nullptr),
	  m_map(nullptr),
	  m_tiles(nullptr),
	  m_palette(nullptr),
	  m_zoom(6)
{
	m_mgr.SetManagedWindow(this);

	m_mapedit = new Map2DEditor(this);
	m_tileset = new TilesetEditor(this);
	m_mapedit->SetPixelSize(m_zoom);
	m_tileset->SetPixelSize(4);

	// add the panes to the manager
	m_mgr.SetDockSizeConstraint(0.4, 0.4);
	m_mgr.AddPane(m_tileset, wxAuiPaneInfo().Right().Layer(1).MinSize(100, 100).BestSize(450, 450).FloatingSize(450, 450).Caption("Tiles"));
	m_mgr.AddPane(m_mapedit, wxAuiPaneInfo().CenterPane());

	// tell the manager to "commit" all the changes just made
	m_mgr.Update();
	UpdateUI();

	// Key events don't bubble up from focused children, so route both canvases' keys
	// through the frame handler, as the blockset editor does.
	this->Connect(wxEVT_KEY_DOWN, wxKeyEventHandler(Map2DEditorFrame::OnKeyPress), nullptr, this);
	m_mapedit->Connect(wxEVT_KEY_DOWN, wxKeyEventHandler(Map2DEditorFrame::OnKeyPress), nullptr, this);
	m_tileset->Connect(wxEVT_KEY_DOWN, wxKeyEventHandler(Map2DEditorFrame::OnKeyPress), nullptr, this);
}

void Map2DEditorFrame::Open(const std::string& map_name)
{
	if (m_gd == nullptr)
	{
		return;
	}
	auto map = m_gd->GetTilemap(map_name);
	if (!m_mapedit->Open(map))
	{
		auto game = m_gd;
		ClearGameData();
		SetGameData(game);
		wxLogError("Cannot open the tilemap. Check its dimensions, tileset and palette.");
		return;
	}
	m_map = map;
	m_tiles = m_gd->GetTileset(m_map->GetTileset());
	m_palette = m_mapedit->GetActivePalette();
	m_tileset->Open(m_tiles->GetData());
	m_tileset->SetActivePalette(m_palette->GetName());
	m_tileset->SelectTile(0);
	InitCombos();
	UpdateUI();
	FireEvent(EVT_PROPERTIES_UPDATE);
	FireEvent(EVT_STATUSBAR_UPDATE);
}

void Map2DEditorFrame::SetGameData(std::shared_ptr<GameData> gd)
{
	if (m_gd && gd != m_gd) ClearGameData();
	m_gd = gd;
	m_tileset->SetGameData(gd);
	m_mapedit->SetGameData(gd);
}

void Map2DEditorFrame::ClearGameData()
{
	m_gd = nullptr;
	m_map.reset();
	m_tiles.reset();
	m_palette.reset();
	m_tileset_list.Clear();
	m_palette_list.Clear();
	m_tileset->SetGameData(nullptr);
	m_mapedit->ClearGameData();
	if (m_tileset_select != nullptr)
	{
		m_tileset_select->Clear();
	}
	if (m_palette_select != nullptr)
	{
		m_palette_select->Clear();
	}
}

void Map2DEditorFrame::SetActivePalette(const std::string& name)
{
	auto palette = m_gd ? m_gd->GetPalette(name) : nullptr;
	if (m_map && palette && palette->GetData() && palette->GetData()->ColourInRange(15))
	{
		m_palette = palette;
		m_mapedit->SetActivePalette(name);
		m_tileset->SetActivePalette(name);
		if (m_palette_select != nullptr)
		{
			m_palette_select->SetStringSelection(name);
		}
		FireEvent(EVT_PROPERTIES_UPDATE);
	}
}

void Map2DEditorFrame::SetTileset(const std::string& name)
{
	auto tiles = m_gd ? m_gd->GetTileset(name) : nullptr;
	if (m_map && tiles && m_mapedit->SetTileset(name))
	{
		m_tiles = tiles;
		m_map->SetTileset(name);
		m_tileset->Open(tiles->GetData());
		m_mapedit->SetDrawTile(0);
		m_tileset->SelectTile(0);
		if (m_tileset_select != nullptr)
		{
			m_tileset_select->SetStringSelection(name);
		}
		UpdateUI();
		FireEvent(EVT_PROPERTIES_UPDATE);
	}
}

void Map2DEditorFrame::OnKeyPress(wxKeyEvent& evt)
{
	// Box-selection shortcuts (Esc, Delete, Ctrl+C/X/V/A, Ctrl+H/E/P) take precedence
	// while that mode is active.
	if (!m_map)
	{
		evt.Skip();
		return;
	}
	if (m_mapedit->HandleKeyDown(evt.GetKeyCode(), evt.GetModifiers()))
	{
		UpdateUI();
		FireEvent(EVT_STATUSBAR_UPDATE);
		return;
	}
	switch (evt.GetKeyCode())
	{
	// Cycles the draw tile through all 2048 possible indices, valid or not:
	// +/-1 plain, +/-10 with Shift, +/-100 with Ctrl.
	case '+':
	case '=':
	case WXK_NUMPAD_ADD:
		CycleDrawTile(evt.ControlDown() ? 100 : (evt.ShiftDown() ? 10 : 1));
		break;
	case '-':
	case '_':
	case WXK_NUMPAD_SUBTRACT:
		CycleDrawTile(evt.ControlDown() ? -100 : (evt.ShiftDown() ? -10 : -1));
		break;
	default:
		evt.Skip();
		break;
	}
}

void Map2DEditorFrame::CycleDrawTile(int delta)
{
	auto tile = m_mapedit->GetDrawTile();
	tile.SetIndex(static_cast<uint16_t>(((tile.GetIndex() + delta) % 2048 + 2048) % 2048));
	m_mapedit->SetDrawTile(tile);
	// Track the tiles pane selection; out-of-range indices simply have no cell to select.
	m_tileset->SelectTile(tile.GetIndex() < m_tiles->GetData()->GetTileCount() ? tile.GetIndex() : -1);
	FireEvent(EVT_STATUSBAR_UPDATE);
}

void Map2DEditorFrame::RedrawTiles(int index) const
{
	m_mapedit->RedrawTiles(index);
	m_tileset->RedrawTiles(index);
}

bool Map2DEditorFrame::ExportBin(const std::string& filename) const
{
	return m_map && m_map->GetData()->Save(filename, Tilemap2D::FromFileExtension(filename));
}

bool Map2DEditorFrame::ExportPng(const std::string& filename) const
{
	if (!m_map || !m_tiles || !m_palette || !m_palette->GetData()->ColourInRange(15) ||
	    !m_tiles->GetData()->GetTileCount() ||
	    !m_mapedit->CanResize(m_mapedit->GetTilemapWidth(), m_mapedit->GetTilemapHeight())) return false;
	int width = m_map->GetData()->GetWidth() * m_tiles->GetData()->GetTileWidth();
	int height = m_map->GetData()->GetHeight() * m_tiles->GetData()->GetTileHeight();
	ImageBufferWx buf(width, height);
	buf.InsertMap(0, 0, 0, *m_map->GetData(), *m_tiles->GetData());
	return buf.WritePNG(filename, {m_palette->GetData()}, true);
}

bool Map2DEditorFrame::ExportCsv(const std::string& filename) const
{
	if (!m_map) return false;
	std::ofstream fs(filename);
	fs << m_map->GetData()->ToCsv();
	fs.close();
	return fs.good();
}

bool Map2DEditorFrame::ImportBin(const std::string& filename, uint16_t base, int width, int height) const
{
	if (!m_map) return false;
	const auto compression = Tilemap2D::FromFileExtension(filename);
	if (compression == Tilemap2D::Compression::NONE &&
	    (width <= 0 || height <= 0 || !IndexedMapImport::FitsPreview(width, height, *m_tiles->GetData())))
		return false;
	Tilemap2D next;
	return next.Open(filename, width, height, compression, base) && m_mapedit->ReplaceMap(std::move(next));
}

bool Map2DEditorFrame::ImportCsv(const std::string& filename) const
{
	std::ifstream fs(filename);
	if (!m_map || !fs) return false;
	try
	{
		std::string csv(std::istreambuf_iterator<char>(fs), {});
		if (!fs.bad()) return m_mapedit->ReplaceMap(Tilemap2D::FromCsv(csv));
	}
	catch (const std::exception& ex)
	{
		Debug(ex.what());
	}
	return false;
}

void Map2DEditorFrame::OnZoomChange(wxCommandEvent& evt)
{
	if (!m_zoomslider) return;
	m_zoom = m_zoomslider->GetValue();
	m_mapedit->SetPixelSize(m_zoomslider->GetValue());
	FireEvent(EVT_STATUSBAR_UPDATE);
	evt.Skip();
}

void Map2DEditorFrame::OnTilesetZoomChange(wxCommandEvent& evt)
{
	if (!m_tileset_zoomslider) return;
	m_tileset->SetPixelSize(m_tileset_zoomslider->GetValue());
	evt.Skip();
}

void Map2DEditorFrame::OnTileChanged(wxCommandEvent& evt)
{
	if (!m_tiles || !m_mapedit->IsSelectionValid())
	{
		UpdateUI();
		FireEvent(EVT_STATUSBAR_UPDATE);
		return;
	}
	UpdateUI();
	const auto tile = m_mapedit->GetSelectedTile();
	m_mapedit->SetDrawTile(tile);
	m_tileset->SelectTile(tile.GetIndex() < m_tiles->GetData()->GetTileCount() ? tile.GetIndex() : -1);
	FireEvent(EVT_STATUSBAR_UPDATE);
	evt.Skip();
}

void Map2DEditorFrame::OnTileHovered(wxCommandEvent& evt)
{
	FireEvent(EVT_STATUSBAR_UPDATE);
	evt.Skip();
}

void Map2DEditorFrame::OnTilePicked(wxCommandEvent& evt)
{
	// A right-click pick on the canvas: keep the tiles pane and the
	// status bar in step with the canvas's new draw tile.
	if (!m_map) return;
	const auto tile = m_mapedit->GetDrawTile();
	m_tileset->SelectTile(tile.GetIndex() < m_tiles->GetData()->GetTileCount() ? tile.GetIndex() : -1);
	FireEvent(EVT_STATUSBAR_UPDATE);
	evt.Skip();
}

void Map2DEditorFrame::OnMapChanged(wxCommandEvent& evt)
{
	if (!m_map) return;
	if (m_mapedit->GetMode() == Map2DEditor::Mode::SELECT && m_mapedit->IsSelectionValid())
	{
		const auto tile = m_mapedit->GetSelectedTile();
		m_mapedit->SetDrawTile(tile);
		m_tileset->SelectTile(tile.GetIndex() < m_tiles->GetData()->GetTileCount() ? tile.GetIndex() : -1);
	}
	UpdateUI();
	FireEvent(EVT_PROPERTIES_UPDATE);
	FireEvent(EVT_STATUSBAR_UPDATE);
	evt.Skip();
}

void Map2DEditorFrame::OnTileSelect(wxCommandEvent& evt)
{
	unsigned long tileId;
	if (m_tiles && evt.GetString().ToULong(&tileId) && tileId < m_tiles->GetData()->GetTileCount())
	{
		const Tile tile(static_cast<uint16_t>(tileId));
		// Picking a tile arms drawing, but doesn't yank an already-selected shape tool
		// back to the pencil.
		if (!Map2DEditor::IsDrawMode(m_mapedit->GetMode()))
		{
			m_mapedit->SetMode(Map2DEditor::Mode::PENCIL);
		}
		m_mapedit->SetDrawTile(tile);
		UpdateUI();
	}
	FireEvent(EVT_STATUSBAR_UPDATE);
	evt.Skip();
}

void Map2DEditorFrame::OnTileEditRequested(wxCommandEvent& evt)
{
	unsigned long index;
	if (!m_tiles || !evt.GetString().ToULong(&index) || index >= m_tiles->GetData()->GetTileCount()) return;
	SetPaneVisibility(m_tileset, true);
	m_tileset->RevealTile(index);
	m_tileset->SetFocus();
	UpdateUI();
}

void Map2DEditorFrame::OnTilesetSelect(wxCommandEvent& /*evt*/)
{
	if (!m_gd || !m_map || !m_tileset_select)
	{
		return;
	}
	SetTileset(m_tileset_select->GetValue().ToStdString());
	m_tileset_select->SetStringSelection(m_map->GetTileset());
}

void Map2DEditorFrame::OnPaletteSelect(wxCommandEvent& /*evt*/)
{
	if (!m_gd || !m_map || !m_palette_select)
	{
		return;
	}
	SetActivePalette(m_palette_select->GetValue().ToStdString());
	m_palette_select->SetStringSelection(m_palette->GetName());
}

void Map2DEditorFrame::InitCombos() const
{
	if (!m_gd) return;
	std::vector<wxString> tileset_list;
	const auto& tilesets = m_gd->GetAllTilesets();
	tileset_list.reserve(tilesets.size());
	m_tileset_list.Clear();
	for (const auto& ts : tilesets)
	{
		if (!ts.second || !ts.second->GetData() || !ts.second->GetData()->GetTileCount()) continue;
		tileset_list.push_back(ts.first);
		m_tileset_list.Add(ts.first);
	}
	if (m_tileset_select != nullptr)
	{
		m_tileset_select->Clear();
		m_tileset_select->Append(tileset_list);
	}
	std::vector<wxString> palette_list;
	const auto& palettes = m_gd->GetAllPalettes();
	palette_list.reserve(palettes.size());
	m_palette_list.Clear();
	for (const auto& p : palettes)
	{
		// Rendering and PNG export read all 16 hardware slots, even for unused colours.
		if (!p.second || !p.second->GetData() || !p.second->GetData()->ColourInRange(15)) continue;
		palette_list.push_back(p.first);
		m_palette_list.Add(p.first);
	}
	if (m_palette_select != nullptr)
	{
		m_palette_select->Clear();
		m_palette_select->Append(palette_list);
	}

	if (m_tiles != nullptr && m_tileset_select != nullptr)
	{
		m_tileset_select->SetStringSelection(m_tiles->GetName());
	}
	if (m_palette != nullptr && m_palette_select != nullptr)
	{
		m_palette_select->SetStringSelection(m_palette->GetName());
	}
}

std::string Map2DEditorFrame::PrettyPrintTile(const Map2DEditor::TilePosition& tp) const
{
	std::ostringstream ss;
	auto t = m_mapedit->GetTileAtPosition(tp);
	ss << "(" << tp.x << ", " << tp.y << ") [" << t.GetIndex() << "]";
	return ss.str();
}

std::string Map2DEditorFrame::PrettyPrintMode() const
{
	std::ostringstream ss;
	switch (m_mapedit->GetMode())
	{
	case Map2DEditor::Mode::SELECT:
		ss << "SELECT";
		break;
	case Map2DEditor::Mode::BOX_SELECT:
		ss << "BOX SELECT";
		break;
	case Map2DEditor::Mode::PENCIL:
		ss << "DRAW";
		break;
	case Map2DEditor::Mode::LINE:
		ss << "DRAW LINE";
		break;
	case Map2DEditor::Mode::RECTANGLE_FILLED:
		ss << "DRAW FILLED RECTANGLE";
		break;
	case Map2DEditor::Mode::RECTANGLE_OUTLINE:
		ss << "DRAW RECTANGLE";
		break;
	case Map2DEditor::Mode::CIRCLE_FILLED:
		ss << "DRAW FILLED CIRCLE";
		break;
	case Map2DEditor::Mode::CIRCLE_OUTLINE:
		ss << "DRAW CIRCLE";
		break;
	case Map2DEditor::Mode::FILL:
		ss << "FILL";
		break;
	default:
		ss << "?";
	}
	if (Map2DEditor::IsDrawMode(m_mapedit->GetMode()))
	{
		auto tile = m_mapedit->GetDrawTile();
		ss << " - Tile " << tile.GetIndex();
		if (tile.Attributes().getAttribute(TileAttributes::Attribute::ATTR_HFLIP)) ss << " H";
		if (tile.Attributes().getAttribute(TileAttributes::Attribute::ATTR_VFLIP)) ss << " V";
		if (tile.Attributes().getAttribute(TileAttributes::Attribute::ATTR_PRIORITY)) ss << " P";
	}
	return ss.str();
}

void Map2DEditorFrame::UpdateStatusBar(wxStatusBar& status, wxCommandEvent& /*evt*/) const
{
	std::ostringstream ss;
	if (m_mapedit->IsSelectionValid())
	{
		ss << "Tile: " << PrettyPrintTile(m_mapedit->GetSelection());
		if (m_mapedit->IsHoverValid())
		{
			ss << " (Cursor at tile " << PrettyPrintTile(m_mapedit->GetHover()) << ")";
		}
	}
	else if (m_mapedit->IsHoverValid())
	{
		ss << "Cursor at tile " << PrettyPrintTile(m_mapedit->GetHover());
	}
	status.SetStatusText(ss.str(), 0);
	status.SetStatusText(PrettyPrintMode(), 1);
	status.SetStatusText(wxString::Format("Zoom: %d%%", m_zoom * 100), 2);
}

void Map2DEditorFrame::InitStatusBar(wxStatusBar& status) const
{
	status.SetFieldsCount(3);
	status.SetStatusText("", 0);
	status.SetStatusText("", 1);
	status.SetStatusText("", 2);
}

void Map2DEditorFrame::InitProperties(wxPropertyGridManager& props) const
{
	if (ArePropsInitialised() == false)
	{
		props.GetGrid()->Clear();
		props.Append(new wxPropertyCategory("Main", "M"));
		props.Append(new wxStringProperty("Name", "N", ""))->Enable(false);
		props.Append(new wxStringProperty("Start Address", "SA", "0x000000"))->Enable(false);
		props.Append(new wxStringProperty("End Address", "EA", "0x000000"))->Enable(false);
		props.Append(new wxFileProperty("Filename", "FN", "untitled.bin"))->Enable(false);
		props.Append(new wxStringProperty("Original Size", "OS", "0 bytes"))->Enable(false);
		props.Append(new wxStringProperty("Uncompressed Size", "US", "0 bytes"))->Enable(false);
		props.Append(new wxPropertyCategory("Map", "Ma"));
		props.Append(new wxEnumProperty("Tileset", "T", m_tileset_list));
		props.Append(new wxEnumProperty("Palette", "P", m_palette_list));
		props.Append(new wxStringProperty("Compression", "C", ""))->Enable(false);
		props.Append(new wxIntProperty("Tile Count", "#", 0))->Enable(false);
		props.Append(new wxIntProperty("Tile Width", "TW", 0))->Enable(false);
		props.Append(new wxIntProperty("Tile Height", "TH", 0))->Enable(false);
		props.Append(new wxIntProperty("Map Width", "W", 0))->Enable(false);
		props.Append(new wxIntProperty("Map Height", "H", 0))->Enable(false);
		props.Append(new wxIntProperty("Map Left", "L", 0));
		props.Append(new wxIntProperty("Map Top", "To", 0));
		props.Append(new wxStringProperty("Base Tile", "B", "0x0000"));
		RefreshProperties(props);
	}
	EditorFrame::InitProperties(props);
}

void Map2DEditorFrame::UpdateProperties(wxPropertyGridManager& props) const
{
	EditorFrame::UpdateProperties(props);
	if (ArePropsInitialised() == true)
	{
		RefreshProperties(props);
	}
}

void Map2DEditorFrame::OnPropertyChange(wxPropertyGridEvent& evt)
{
	wxPGProperty* property = evt.GetProperty();
	if (!m_map || !property)
	{
		return;
	}

	const wxString& name = property->GetName();
	if (name == "P")
	{
		// Palette change
		SetActivePalette(property->GetValueAsString().ToStdString());
	}
	else if (name == "T")
	{
		// Tileset change
		SetTileset(property->GetValueAsString().ToStdString());
	}
	else if (name == "B")
	{
		unsigned long base;
		if (property->GetValueAsString().ToULong(&base, 0) && base <= 0xFFFF)
		{
			m_mapedit->SetMapProperties(base, m_map->GetData()->GetLeft(), m_map->GetData()->GetTop());
		}
	}
	else if (name == "To" || name == "L")
	{
		const auto value = property->GetValue().GetLong();
		if (value >= 0 && value <= 255)
		{
			const auto map = m_map->GetData();
			m_mapedit->SetMapProperties(map->GetBase(), name == "L" ? value : map->GetLeft(),
			                            name == "To" ? value : map->GetTop());
		}
	}
	FireEvent(EVT_PROPERTIES_UPDATE);
}

void Map2DEditorFrame::InitMenu(wxMenuBar& menu, ImageList& ilist) const
{
	auto* parent = m_mgr.GetManagedWindow();

	ClearMenu(menu);
	auto& fileMenu = *menu.GetMenu(menu.FindMenu("File"));
	AddMenuItem(fileMenu, 0, ID_FILE_EXPORT_BIN, "Export Tilemap as Binary...");
	AddMenuItem(fileMenu, 1, ID_FILE_EXPORT_CSV, "Export Tilemap as CSV...");
	AddMenuItem(fileMenu, 2, ID_FILE_EXPORT_PNG, "Export Tilemap as PNG...");
	AddMenuItem(fileMenu, 3, ID_FILE_IMPORT_BIN, "Import Tilemap from Binary...");
	AddMenuItem(fileMenu, 4, ID_FILE_IMPORT_CSV, "Import Tilemap from CSV...");
	AddMenuItem(fileMenu, 5, ID_FILE_IMPORT_MAP_PNG, "Import 2D Image from Indexed PNG...");
	auto& editMenu = AddMenu(menu, 1, ID_EDIT, "Edit");
	AddMenuItem(editMenu, 0, ID_EDIT_UNDO, "Undo\tCtrl+Z");
	AddMenuItem(editMenu, 1, ID_EDIT_REDO, "Redo\tCtrl+Y");
	auto& viewMenu = AddMenu(menu, 2, ID_VIEW, "View");
	AddMenuItem(viewMenu, 0, ID_VIEW_TOGGLE_GRIDLINES, "Gridlines", wxITEM_CHECK);
	AddMenuItem(viewMenu, 1, ID_VIEW_TOGGLE_TILE_NOS, "Tile Numbers", wxITEM_CHECK);
	AddMenuItem(viewMenu, 2, ID_VIEW_TOGGLE_ALPHA, "Show Alpha as Black", wxITEM_CHECK);
	auto& toolsMenu = AddMenu(menu, 3, ID_TOOLS, "Tools");
	AddMenuItem(toolsMenu, 0, ID_TOOLS_TILES, "Tiles", wxITEM_CHECK);
	AddMenuItem(toolsMenu, 1, ID_TOOLS_TILEMAP_TOOLBAR, "Tilemap Toolbar", wxITEM_CHECK);
	AddMenuItem(toolsMenu, 2, ID_TOOLS_TILESET_TOOLBAR, "Tileset Toolbar", wxITEM_CHECK);
	AddMenuItem(toolsMenu, 3, ID_TOOLS_TOOLS_TOOLBAR, "Tools Toolbar", wxITEM_CHECK);

	wxAuiToolBar* tilemap_tb = new wxAuiToolBar(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxAUI_TB_DEFAULT_STYLE | wxAUI_TB_HORIZONTAL);

	// Same IDs as the Edit menu entries, so they share the handler and enable state.
	tilemap_tb->AddTool(ID_EDIT_UNDO, "Undo", ilist.GetImage("undo"), "Undo (Ctrl+Z)");
	tilemap_tb->AddTool(ID_EDIT_REDO, "Redo", ilist.GetImage("redo"), "Redo (Ctrl+Y)");
	tilemap_tb->AddSeparator();
	tilemap_tb->AddTool(ID_TOGGLE_GRIDLINES, "Toggle Gridlines", ilist.GetImage("gridlines"), "Toggle Gridlines", wxITEM_CHECK);
	tilemap_tb->AddTool(ID_TOGGLE_TILE_NUMBERS, "Toggle Tile Numbers", ilist.GetImage("tile_nums"), "Toggle Tile Numbers", wxITEM_CHECK);
	tilemap_tb->AddTool(ID_TOGGLE_ALPHA, "Toggle Alpha", ilist.GetImage("alpha"), "Toggle Alpha", wxITEM_CHECK);
	tilemap_tb->AddSeparator();
	tilemap_tb->AddTool(ID_INSERT_ROW_BEFORE, "Insert Row Above", ilist.GetImage("insert_row_before"), "Insert Row Above");
	tilemap_tb->AddTool(ID_INSERT_ROW_AFTER, "Insert Row Below", ilist.GetImage("insert_row_after"), "Insert Row Below");
	tilemap_tb->AddTool(ID_DELETE_ROW, "Delete Row", ilist.GetImage("delete_row"), "Delete Row");
	tilemap_tb->AddTool(ID_INSERT_COLUMN_BEFORE, "Insert Column To Left", ilist.GetImage("insert_column_before"), "Insert Column To Left");
	tilemap_tb->AddTool(ID_INSERT_COLUMN_AFTER, "Insert Column To Right", ilist.GetImage("insert_column_after"), "Insert Column To Right");
	tilemap_tb->AddTool(ID_DELETE_COLUMN, "Delete Column", ilist.GetImage("delete_column"), "Delete Column");
	tilemap_tb->AddSeparator();
	tilemap_tb->AddTool(ID_HFLIP_TILE, "Horizontally Flip Tile", ilist.GetImage("hflip"), "Horizontally Flip Tile");
	tilemap_tb->AddTool(ID_VFLIP_TILE, "Vertically Flip Tile", ilist.GetImage("vflip"), "Vertically Flip Tile");
	tilemap_tb->AddTool(ID_TOGGLE_TILE_PRIORITY, "Toggle Tile Priority", ilist.GetImage("priority"), "Toggle Tile Priority");
	tilemap_tb->AddSeparator();
	tilemap_tb->AddLabel(wxID_ANY, "Zoom:");
	m_zoomslider = new wxSlider(tilemap_tb, ID_ZOOM_SLIDER, m_zoom, 1, 16, wxDefaultPosition, wxSize(80, wxDefaultCoord));
	tilemap_tb->AddControl(m_zoomslider, "Zoom");
	AddToolbar(m_mgr, *tilemap_tb, "Tilemap", "Tilemap Tools", wxAuiPaneInfo().ToolbarPane().Top().Row(1).Position(1));
	wxAuiToolBar* tileset_tb = new wxAuiToolBar(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxAUI_TB_DEFAULT_STYLE | wxAUI_TB_HORIZONTAL);
	m_tileset_select = new wxComboBox(tileset_tb, ID_TILESET_SELECT, "", wxDefaultPosition, wxDefaultSize, {}, wxCB_DROPDOWN | wxCB_READONLY);
	m_palette_select = new wxComboBox(tileset_tb, ID_PALETTE_SELECT, "", wxDefaultPosition, wxDefaultSize, {}, wxCB_DROPDOWN | wxCB_READONLY);
	m_tileset_zoomslider = new wxSlider(tileset_tb, ID_TILESET_ZOOM, m_tileset->GetPixelSize(), 1, 16, wxDefaultPosition, wxSize(80, wxDefaultCoord));
	tileset_tb->SetToolBitmapSize(wxSize(16, 16));
	tileset_tb->AddLabel(wxID_ANY, "Tileset:");
	tileset_tb->AddControl(m_tileset_select, "Tileset");
	tileset_tb->AddLabel(wxID_ANY, "Palette:");
	tileset_tb->AddControl(m_palette_select, "Palette");
	tileset_tb->AddSeparator();
	tileset_tb->AddTool(ID_TILESET_TOGGLE_GRIDLINES, "Toggle Gridlines", ilist.GetImage("gridlines"), "Toggle Gridlines", wxITEM_CHECK);
	tileset_tb->AddTool(ID_TILESET_ALPHA, "Toggle Alpha", ilist.GetImage("alpha"), "Toggle Alpha", wxITEM_CHECK);
	tileset_tb->AddTool(ID_TILESET_TILE_NUMBERS, "Toggle Tile Numbers", ilist.GetImage("tile_nums"), "Toggle Tile Numbers", wxITEM_CHECK);
	tileset_tb->AddLabel(wxID_ANY, "Zoom:");
	tileset_tb->AddControl(m_tileset_zoomslider, "Zoom");
	AddToolbar(m_mgr, *tileset_tb, "Tileset", "Tileset Tools", wxAuiPaneInfo().ToolbarPane().Top().Row(1).Position(2));

	// Check items with the exclusivity managed in UpdateUI, matching the tileset editor's
	// tools toolbar: wxAuiToolBar cannot untoggle a radio item programmatically.
	wxAuiToolBar* tools_tb = new wxAuiToolBar(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxAUI_TB_DEFAULT_STYLE | wxAUI_TB_VERTICAL);
	tools_tb->SetToolBitmapSize(wxSize(16, 16));
	tools_tb->AddTool(ID_SELECT, "Select", ilist.GetImage("mouse"), "Select", wxITEM_CHECK);
	tools_tb->AddTool(ID_BOX_SELECT, "Select Cells", ilist.GetImage("select_rect"),
		"Select Cells (drag to move, Shift+drag to copy, Ctrl+drag to stamp, Ctrl+C/X/V, Ctrl+H/E/P to toggle flips/priority)", wxITEM_CHECK);
	tools_tb->AddTool(ID_PENCIL, "Pencil", ilist.GetImage("pencil"), "Pencil", wxITEM_CHECK);
	tools_tb->AddTool(ID_LINE, "Draw Line", ilist.GetImage("line"), "Draw Line", wxITEM_CHECK);
	tools_tb->AddTool(ID_RECT_FILLED, "Draw Filled Rectangle", ilist.GetImage("rect_filled"), "Draw Filled Rectangle", wxITEM_CHECK);
	tools_tb->AddTool(ID_RECT_OUTLINE, "Draw Outlined Rectangle", ilist.GetImage("rect_outline"), "Draw Outlined Rectangle", wxITEM_CHECK);
	tools_tb->AddTool(ID_CIRCLE_FILLED, "Draw Filled Circle", ilist.GetImage("circle_filled"), "Draw Filled Circle", wxITEM_CHECK);
	tools_tb->AddTool(ID_CIRCLE_OUTLINE, "Draw Outlined Circle", ilist.GetImage("circle_outline"), "Draw Outlined Circle", wxITEM_CHECK);
	tools_tb->AddTool(ID_FILL, "Fill", ilist.GetImage("fill"), "Fill", wxITEM_CHECK);
	AddToolbar(m_mgr, *tools_tb, "Tools", "Tools", wxAuiPaneInfo().ToolbarPane().Left().Row(1).Position(1));
	
	InitCombos();
	UpdateUI();

	m_mgr.Update();
}

void Map2DEditorFrame::OnMenuClick(wxMenuEvent& evt)
{
	if (!m_map)
	{
		evt.Skip();
		return;
	}
	switch (evt.GetId())
	{
	case ID_FILE_EXPORT_BIN:
		OnExportBin();
		break;
	case ID_FILE_EXPORT_CSV:
		OnExportCsv();
		break;
	case ID_FILE_EXPORT_PNG:
		OnExportPng();
		break;
	case ID_FILE_IMPORT_MAP_PNG:
		OnImportPng();
		break;
	case ID_FILE_IMPORT_BIN:
		OnImportBin();
		break;
	case ID_FILE_IMPORT_CSV:
		OnImportCsv();
		break;
	case ID_VIEW_TOGGLE_GRIDLINES:
	case ID_TOGGLE_GRIDLINES:
		m_mapedit->SetBordersEnabled(!m_mapedit->GetBordersEnabled());
		break;
	case ID_VIEW_TOGGLE_TILE_NOS:
	case ID_TOGGLE_TILE_NUMBERS:
		m_mapedit->SetTileNumbersEnabled(!m_mapedit->GetTileNumbersEnabled());
		break;
	case ID_VIEW_TOGGLE_ALPHA:
	case ID_TOGGLE_ALPHA:
		m_mapedit->SetAlphaEnabled(!m_mapedit->GetAlphaEnabled());
		break;
	case ID_TOOLS_TILES:
		SetPaneVisibility(m_tileset, !IsPaneVisible(m_tileset));
		break;
	case ID_TOOLS_TILEMAP_TOOLBAR:
		SetToolbarVisibility("Tilemap", !IsToolbarVisible("Tilemap"));
		break;
	case ID_TOOLS_TILESET_TOOLBAR:
		SetToolbarVisibility("Tileset", !IsToolbarVisible("Tileset"));
		break;
	case ID_TOOLS_TOOLS_TOOLBAR:
		SetToolbarVisibility("Tools", !IsToolbarVisible("Tools"));
		break;
	case ID_EDIT_UNDO:
		m_mapedit->Undo();
		break;
	case ID_EDIT_REDO:
		m_mapedit->Redo();
		break;
	case ID_INSERT_ROW_BEFORE:
		if (m_mapedit->IsSelectionValid())
		{
			if (!m_mapedit->InsertRow(m_mapedit->GetSelection().y)) break;
			auto sel = m_mapedit->GetSelection();
			sel.y++;
			m_mapedit->SetSelection(sel);
		}
		break;
	case ID_INSERT_ROW_AFTER:
		if (m_mapedit->IsSelectionValid())
		{
			m_mapedit->InsertRow(m_mapedit->GetSelection().y + 1);
		}
		break;
	case ID_DELETE_ROW:
		if (m_mapedit->IsSelectionValid())
		{
			m_mapedit->DeleteRow(m_mapedit->GetSelection().y);
		}
		break;
	case ID_INSERT_COLUMN_BEFORE:
		if (m_mapedit->IsSelectionValid())
		{
			if (!m_mapedit->InsertColumn(m_mapedit->GetSelection().x)) break;
			auto sel = m_mapedit->GetSelection();
			sel.x++;
			m_mapedit->SetSelection(sel);
		}
		break;
	case ID_INSERT_COLUMN_AFTER:
		if (m_mapedit->IsSelectionValid())
		{
			m_mapedit->InsertColumn(m_mapedit->GetSelection().x + 1);
		}
		break;
	case ID_DELETE_COLUMN:
		if (m_mapedit->IsSelectionValid())
		{
			m_mapedit->DeleteColumn(m_mapedit->GetSelection().x);
		}
		break;
	case ID_HFLIP_TILE:
	case ID_VFLIP_TILE:
	case ID_TOGGLE_TILE_PRIORITY:
	{
		// Match the keyboard shortcuts, including transforming the brush in draw mode.
		const int key = evt.GetId() == ID_HFLIP_TILE ? 'H' : evt.GetId() == ID_VFLIP_TILE ? 'V' : 'P';
		m_mapedit->HandleKeyDown(key, wxMOD_NONE);
		break;
	}
	case ID_SELECT:
		m_mapedit->SetMode(Map2DEditor::Mode::SELECT);
		break;
	case ID_BOX_SELECT:
		m_mapedit->SetMode(Map2DEditor::Mode::BOX_SELECT);
		break;
	case ID_PENCIL:
		m_mapedit->SetMode(Map2DEditor::Mode::PENCIL);
		break;
	case ID_LINE:
		m_mapedit->SetMode(Map2DEditor::Mode::LINE);
		break;
	case ID_RECT_FILLED:
		m_mapedit->SetMode(Map2DEditor::Mode::RECTANGLE_FILLED);
		break;
	case ID_RECT_OUTLINE:
		m_mapedit->SetMode(Map2DEditor::Mode::RECTANGLE_OUTLINE);
		break;
	case ID_CIRCLE_FILLED:
		m_mapedit->SetMode(Map2DEditor::Mode::CIRCLE_FILLED);
		break;
	case ID_CIRCLE_OUTLINE:
		m_mapedit->SetMode(Map2DEditor::Mode::CIRCLE_OUTLINE);
		break;
	case ID_FILL:
		m_mapedit->SetMode(Map2DEditor::Mode::FILL);
		break;
	case ID_TILESET_ALPHA:
		m_tileset->SetAlphaEnabled(!m_tileset->GetAlphaEnabled());
		break;
	case ID_TILESET_TILE_NUMBERS:
		m_tileset->SetTileNumbersEnabled(!m_tileset->GetTileNumbersEnabled());
		break;
	case ID_TILESET_TOGGLE_GRIDLINES:
		m_tileset->SetBordersEnabled(!m_tileset->GetBordersEnabled());
		break;
	default:
		break;
	}
	UpdateUI();
	FireEvent(EVT_STATUSBAR_UPDATE);
	FireEvent(EVT_PROPERTIES_UPDATE);
	evt.Skip();
}

void Map2DEditorFrame::ClearMenu(wxMenuBar& menu) const
{
	// The toolbar destructor deletes these, but doesn't clear the pointer
	m_palette_select = nullptr;
	m_tileset_select = nullptr;
	m_zoomslider = nullptr;
	m_tileset_zoomslider = nullptr;
	EditorFrame::ClearMenu(menu);
}

void Map2DEditorFrame::UpdateUI() const
{
	CheckMenuItem(ID_TOOLS_TILES, IsPaneVisible(m_tileset));
	CheckMenuItem(ID_TOOLS_TILEMAP_TOOLBAR, IsToolbarVisible("Tilemap"));
	CheckMenuItem(ID_TOOLS_TILESET_TOOLBAR, IsToolbarVisible("Tileset"));
	CheckMenuItem(ID_TOOLS_TOOLS_TOOLBAR, IsToolbarVisible("Tools"));
	if (m_mapedit != nullptr)
	{
		CheckMenuItem(ID_VIEW_TOGGLE_ALPHA, !m_mapedit->GetAlphaEnabled());
		CheckToolbarItem("Tilemap", ID_TOGGLE_ALPHA, !m_mapedit->GetAlphaEnabled());
		CheckMenuItem(ID_VIEW_TOGGLE_GRIDLINES, m_mapedit->GetBordersEnabled());
		CheckToolbarItem("Tilemap", ID_TOGGLE_GRIDLINES, m_mapedit->GetBordersEnabled());
		CheckMenuItem(ID_VIEW_TOGGLE_TILE_NOS, m_mapedit->GetTileNumbersEnabled());
		CheckToolbarItem("Tilemap", ID_TOGGLE_TILE_NUMBERS, m_mapedit->GetTileNumbersEnabled());
		EnableMenuItem(ID_EDIT_UNDO, m_mapedit->CanUndo());
		EnableMenuItem(ID_EDIT_REDO, m_mapedit->CanRedo());
		EnableToolbarItem("Tilemap", ID_EDIT_UNDO, m_mapedit->CanUndo());
		EnableToolbarItem("Tilemap", ID_EDIT_REDO, m_mapedit->CanRedo());
		const bool selected = m_mapedit->IsSelectionValid();
		const int width = m_mapedit->GetTilemapWidth();
		const int height = m_mapedit->GetTilemapHeight();
		const bool addRow = selected && m_mapedit->CanResize(width, height + 1);
		const bool addColumn = selected && m_mapedit->CanResize(width + 1, height);
		EnableToolbarItem("Tilemap", ID_INSERT_ROW_BEFORE, addRow);
		EnableToolbarItem("Tilemap", ID_INSERT_ROW_AFTER, addRow);
		EnableToolbarItem("Tilemap", ID_DELETE_ROW, selected && m_mapedit->GetTilemapHeight() > 1);
		EnableToolbarItem("Tilemap", ID_INSERT_COLUMN_BEFORE, addColumn);
		EnableToolbarItem("Tilemap", ID_INSERT_COLUMN_AFTER, addColumn);
		EnableToolbarItem("Tilemap", ID_DELETE_COLUMN, selected && m_mapedit->GetTilemapWidth() > 1);
		// Mode buttons live on the Tools toolbar as check items, with exclusivity here.
		const auto mode = m_mapedit->GetMode();
		CheckToolbarItem("Tools", ID_SELECT, mode == Map2DEditor::Mode::SELECT);
		CheckToolbarItem("Tools", ID_BOX_SELECT, mode == Map2DEditor::Mode::BOX_SELECT);
		CheckToolbarItem("Tools", ID_PENCIL, mode == Map2DEditor::Mode::PENCIL);
		CheckToolbarItem("Tools", ID_LINE, mode == Map2DEditor::Mode::LINE);
		CheckToolbarItem("Tools", ID_RECT_FILLED, mode == Map2DEditor::Mode::RECTANGLE_FILLED);
		CheckToolbarItem("Tools", ID_RECT_OUTLINE, mode == Map2DEditor::Mode::RECTANGLE_OUTLINE);
		CheckToolbarItem("Tools", ID_CIRCLE_FILLED, mode == Map2DEditor::Mode::CIRCLE_FILLED);
		CheckToolbarItem("Tools", ID_CIRCLE_OUTLINE, mode == Map2DEditor::Mode::CIRCLE_OUTLINE);
		CheckToolbarItem("Tools", ID_FILL, mode == Map2DEditor::Mode::FILL);
	}
	if (m_tileset != nullptr)
	{
		CheckToolbarItem("Tileset", ID_TILESET_ALPHA, !m_tileset->GetAlphaEnabled());
		CheckToolbarItem("Tileset", ID_TILESET_TOGGLE_GRIDLINES, m_tileset->GetBordersEnabled());
		CheckToolbarItem("Tileset", ID_TILESET_TILE_NUMBERS, m_tileset->GetTileNumbersEnabled());
	}

	if (m_map != nullptr && m_tileset_select != nullptr)
	{
		m_tileset_select->SetStringSelection(m_tiles->GetName());
	}
	if (m_palette != nullptr && m_palette_select != nullptr)
	{
		m_palette_select->SetStringSelection(m_palette->GetName());
	}
}

void Map2DEditorFrame::RefreshProperties(wxPropertyGridManager& props) const
{
	if (!m_gd)
	{
		return;
	}
	if (m_tileset_list.GetCount() == 0 || m_palette_list.GetCount() == 0)
	{
		InitCombos();
	}
	if (m_map)
	{
		props.GetGrid()->SetPropertyValue("N", wxString(m_map->GetName()));
		props.GetGrid()->SetPropertyValue("SA", wxString(StrPrintf("0x%06X", m_map->GetStartAddress())));
		props.GetGrid()->SetPropertyValue("EA", wxString(StrPrintf("0x%06X", m_map->GetOrigEndAddress())));
		props.GetGrid()->SetPropertyValue("OS", wxString(StrPrintf("%u bytes", m_map->GetOrigDataLength())));
		props.GetGrid()->SetPropertyValue("FN", wxString(m_map->GetFilename().string()));
		props.GetGrid()->SetPropertyValue("US", wxString(StrPrintf("%zu bytes", m_map->GetData()->GetWidth() * m_map->GetData()->GetHeight() * sizeof(uint16_t))));
		props.GetGrid()->SetPropertyValue("#", wxString(StrPrintf("%zu", m_map->GetData()->GetWidth() * m_map->GetData()->GetHeight())));
		props.GetGrid()->SetPropertyValue("W", wxString(StrPrintf("%zu", m_map->GetData()->GetWidth())));
		props.GetGrid()->SetPropertyValue("H", wxString(StrPrintf("%zu", m_map->GetData()->GetHeight())));
		props.GetGrid()->SetPropertyValue("L", wxString(StrPrintf("%zu", m_map->GetData()->GetLeft())));
		props.GetGrid()->SetPropertyValue("To", wxString(StrPrintf("%zu", m_map->GetData()->GetTop())));
		props.GetGrid()->SetPropertyValue("B", wxString(StrPrintf("0x%04X", m_map->GetBase())));

		switch (m_map->GetData()->GetCompression())
		{
		case Tilemap2D::Compression::NONE:
			props.GetGrid()->SetPropertyValue("C", wxString("None"));
			break;
		case Tilemap2D::Compression::LZ77:
			props.GetGrid()->SetPropertyValue("C", wxString("LZ77"));
			break;
		case Tilemap2D::Compression::RLE:
			props.GetGrid()->SetPropertyValue("C", wxString("RLE"));
			break;
		}
	}
	if (m_palette)
	{
		props.GetGrid()->GetProperty("P")->SetChoices(m_palette_list);
		props.GetGrid()->SetPropertyValue("P", wxString(m_palette->GetName()));
	}
	if (m_tiles)
	{
		props.GetGrid()->GetProperty("T")->SetChoices(m_tileset_list);
		props.GetGrid()->SetPropertyValue("T", wxString(m_tiles->GetName()));
		props.GetGrid()->SetPropertyValue("TW", wxString::Format("%zu", m_tiles->GetData()->GetTileWidth()));
		props.GetGrid()->SetPropertyValue("TH", wxString::Format("%zu", m_tiles->GetData()->GetTileHeight()));
	}
}

void Map2DEditorFrame::OnExportBin()
{
	const wxString default_file = m_map->GetName() + m_map->GetData()->GetFileExtension();
	wxFileDialog fd(this, _("Export Map As Binary"), "", default_file, "RLE Compressed Tilemap (*.rle)|*.rle|LZ77 Compressed Tilemap (*.lz77)|*.lz77|Uncompressed Tilemap (*.bin)|*.bin|All Files (*.*)|*.*", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
	if (fd.ShowModal() != wxID_CANCEL)
	{
		if (!ExportBin(fd.GetPath().ToStdString())) wxLogError("Could not write the tilemap file.");
	}
}

void Map2DEditorFrame::OnExportPng()
{
	const wxString default_file = m_map->GetName() + ".png";
	wxFileDialog fd(this, _("Export Map As PNG"), "", default_file, "PNG Image (*.png)|*.png|All Files (*.*)|*.*", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
	if (fd.ShowModal() != wxID_CANCEL)
	{
		if (!ExportPng(fd.GetPath().ToStdString())) wxLogError("Could not write the tilemap file.");
	}
}

void Map2DEditorFrame::OnExportCsv()
{
	const wxString default_file = m_map->GetName() + ".csv";
	wxFileDialog fd(this, _("Export Map As CSV"), "", default_file, "CSV File (*.csv)|*.csv|All Files (*.*)|*.*", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
	if (fd.ShowModal() != wxID_CANCEL)
	{
		if (!ExportCsv(fd.GetPath().ToStdString())) wxLogError("Could not write the tilemap file.");
	}
}

void Map2DEditorFrame::OnImportBin()
{
	wxFileDialog fd(this, _("Import Map From Binary"), "", "", "Map Files (*.bin, *.rle, *.lz77)|*.bin;*.rle;*.lz77"
		"|RLE Compressed Tilemap (*.rle)|*.rle|LZ77 Compressed Tilemap (*.lz77)|*.lz77|Uncompressed Tilemap (*.bin)"
		"|*.bin|All Files (*.*)|*.*", wxFD_OPEN | wxFD_FILE_MUST_EXIST);
	if (fd.ShowModal() != wxID_OK) return;
	const auto path = fd.GetPath().ToStdString();
	auto prompt = [this](const wxString& label, unsigned long& value, bool base)
	{
		wxString input = wxGetTextFromUser(label, "Import Tilemap",
			wxString::Format(base ? "0x%04lX" : "%lu", value), this);
		if (input.empty()) return false;
		if (input.ToULong(&value, base ? 0 : 10) && value <= 0xFFFF && (base || value)) return true;
		wxLogError("Invalid tilemap value.");
		return false;
	};
	unsigned long base = m_map->GetBase();
	unsigned long width = m_map->GetData()->GetWidth();
	unsigned long height = m_map->GetData()->GetHeight();
	if (!prompt("Enter Tilemap Base", base, true)) return;
	if (Tilemap2D::FromFileExtension(path) == Tilemap2D::Compression::NONE &&
	    (!prompt("Enter Tilemap Width", width, false) || !prompt("Enter Tilemap Height", height, false))) return;
	if (!ImportBin(path, base, width, height))
		wxLogError("Cannot import tilemap. Check the file format and dimensions.");
}

void Map2DEditorFrame::OnImportCsv()
{
	wxFileDialog fd(this, _("Import Map From CSV"), "", "", "CSV File (*.csv)|*.csv|All Files (*.*)|*.*",
		wxFD_OPEN | wxFD_FILE_MUST_EXIST);
	if (fd.ShowModal() == wxID_OK && !ImportCsv(fd.GetPath().ToStdString()))
		wxLogError("Cannot import tilemap. Check the CSV header, tile values and row lengths.");
}

void Map2DEditorFrame::OnImportPng()
{
	const wxString title = "Import 2D Image from Indexed PNG";
	wxFileDialog file(this, title, "", "", "PNG images (*.png)|*.png;*.PNG|All files (*.*)|*.*",
		wxFD_OPEN | wxFD_FILE_MUST_EXIST);
	if (file.ShowModal() != wxID_OK) return;

	try
	{
		auto result = IndexedMapImport::Build(ImageBuffer::ReadIndexedPNG(file.GetPath().ToStdString()),
			*m_map->GetData(), *m_tiles->GetData());
		auto palette = TilesetImportDialog::ConfirmMap(this, *m_gd, result.image, result.tiles,
			*m_tiles, m_palette, result.encodedSize);
		if (!palette) return;

		// Keep the shared entries alive so all views see the new artwork and layout.
		*m_tiles->GetData() = result.tiles;
		if (auto font = std::dynamic_pointer_cast<EndCreditFontEntry>(m_tiles))
		{
			for (size_t i = 0; i < result.tiles.GetTileCount(); ++i)
				font->SetGlyphWidth(i, static_cast<uint8_t>(result.tiles.GetTileWidth()));
		}
		m_tileset->Open(m_tiles->GetData());
		m_tileset->SelectTile(0);
		m_mapedit->ReplaceMap(std::move(result.map));
		SetActivePalette(palette->GetName());
		InitCombos();
	}
	catch (const std::exception& e)
	{
		wxMessageBox(wxString::FromUTF8(e.what()), title, wxOK | wxICON_ERROR, this);
	}
}
