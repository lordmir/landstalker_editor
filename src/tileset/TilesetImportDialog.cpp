#include <tileset/TilesetImportDialog.h>
#include <landstalker/misc/Labels.h>

#include <wx/spinctrl.h>
#include <wx/statbmp.h>
#include <wx/statline.h>
#include <wx/dcmemory.h>
#include <algorithm>

#include <landstalker/palettes/Palette.h>

namespace
{
	wxColour GenesisToWx(uint16_t genesis)
	{
		const Landstalker::Palette::Colour c(genesis);
		return wxColour(c.GetR(), c.GetG(), c.GetB());
	}
}

using namespace Landstalker;

std::shared_ptr<PaletteEntry> TilesetImportDialog::Import(wxWindow* parent, GameData& game,
	Tileset& tiles, PalettePreferences& preferences, std::shared_ptr<PaletteEntry> current, bool animated)
{
	const wxString title = "Import Tileset from Indexed PNG";
	wxFileDialog file(parent, title, "", "", "PNG images (*.png)|*.png;*.PNG|All files (*.*)|*.*",
		wxFD_OPEN | wxFD_FILE_MUST_EXIST);
	if (file.ShowModal() != wxID_OK) return nullptr;
	auto fail = [&](const wxString& msg) -> std::shared_ptr<PaletteEntry>
	{
		wxMessageBox(msg, title, wxOK | wxICON_ERROR, parent);
		return nullptr;
	};

	const auto image = ImageBuffer::ReadIndexedPNG(file.GetPath().ToStdString());
	if (!image.ok) return fail("The PNG could not be decoded.");
	if (!image.indexed) return fail("Choose an indexed PNG with a colour palette. RGB and greyscale images cannot be imported.");
	if (image.palette.empty() || image.max_index < 0 || static_cast<size_t>(image.max_index) >= image.palette.size())
		return fail("The PNG contains a pixel without a corresponding palette entry.");
	if (!current || !current->GetData()) return fail("The tileset has no active palette.");
	const auto available = tiles.CountWholeTiles(image.width, image.height);
	if (!available) return fail("The image is smaller than one complete tile.");
	if (animated && available < tiles.GetTileCount())
		return fail("The sheet does not contain enough tiles for all animation frames.");
	const auto count = animated ? tiles.GetTileCount() : std::min<size_t>(available, 1024);
	const auto depth = tiles.GetTileBitDepth();
	if (!count || !depth || depth > 4) return fail("Unsupported tileset size or colour depth.");
	const int highest = tiles.MaxColourIndexInTiles(image.pixels, image.width, image.height, count);
	if (highest >= (1 << depth))
		return fail(wxString::Format("Colour index %d exceeds the tileset range of 0-%d.", highest, (1 << depth) - 1));

	TilesetImportDialog dlg(parent, game, image, tiles, static_cast<int>(count), animated, current);
	auto palette = dlg.ConfirmPalette(game, preferences);
	if (palette)
		tiles.SetTilesFromIndexedImage(image.pixels, image.width, image.height, dlg.m_count->GetValue());
	return palette;
}

std::shared_ptr<PaletteEntry> TilesetImportDialog::ConfirmMap(wxWindow* parent, GameData& game,
	const Image& image, const Tileset& tiles, TilesetEntry& entry,
	std::shared_ptr<PaletteEntry> current, size_t encodedSize)
{
	const auto cols = image.width / tiles.GetTileWidth();
	const auto rows = image.height / tiles.GetTileHeight();
	auto summary = wxString::Format("%zu x %zu pixels (%zu x %zu cells)\n%zu unique tiles, %zu map bytes",
		image.width, image.height, cols, rows, tiles.GetTileCount(), encodedSize);
	summary += "\nReplaces tileset " + wxString(entry.GetName());
	TilesetImportDialog dlg(parent, game, image, tiles, static_cast<int>(cols * rows), true, current, summary);
	return dlg.ConfirmPalette(game, entry);
}

std::shared_ptr<PaletteEntry> TilesetImportDialog::ConfirmPalette(GameData& game, PalettePreferences& preferences)
{
	if (ShowModal() != wxID_OK) return nullptr;
	auto fail = [&](const wxString& msg) -> std::shared_ptr<PaletteEntry>
	{
		wxMessageBox(msg, GetTitle(), wxOK | wxICON_ERROR, GetParent());
		return nullptr;
	};
	auto palette = m_palettes.at(m_target->GetSelection());
	const auto action = m_action->GetSelection();
	if (action == Create)
	{
		auto rooms = game.GetRoomData();
		const auto name = m_name->GetValue().Trim().Trim(false).ToStdWstring();
		if (!name.empty() && (!Labels::IsValidPath(name) ||
		    !Labels::IsValid(name, Labels::C_ROOM_PALETTES, static_cast<int>(rooms->GetRoomPalettes().size()))))
			return fail("Choose a valid, unique palette name. No tiles were changed.");
		const auto added = rooms->AddRoomPalette();
		if (!added) return fail("The room palette list is full. No tiles were changed.");
		palette = rooms->GetRoomPalette(*added);
		if (!name.empty()) Labels::Update(Labels::C_ROOM_PALETTES, *added, name);
		palette->GetData()->Clear();
		game.RefreshCaches();
	}
	if (action != Keep)
		IndexedTilesetImport::CopyColours(m_image, m_tiles, *palette->GetData());

	auto names = preferences.GetAllPalettes();
	if (std::find(names.begin(), names.end(), palette->GetName()) == names.end())
	{
		names.push_back(palette->GetName());
		preferences.SetAllPalettes(names);
	}
	preferences.SetDefaultPalette(palette->GetName());
	return palette;
}

TilesetImportDialog::TilesetImportDialog(wxWindow* parent, GameData& game, const Image& image,
	const Tileset& tiles, int max_tiles, bool fixedCount, std::shared_ptr<PaletteEntry> current,
	const wxString& mapSummary)
	: wxDialog(parent, wxID_ANY, mapSummary.empty() ? "Import Tileset from Indexed PNG" : "Import 2D Image from Indexed PNG", wxDefaultPosition, wxDefaultSize,
		wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
	  m_image(image), m_tiles(tiles), m_tile_w(tiles.GetTileWidth()), m_tile_h(tiles.GetTileHeight()),
	  m_bpp(tiles.GetTileBitDepth())
{
	auto* outer = new wxBoxSizer(wxVERTICAL);
	auto* top = new wxBoxSizer(wxHORIZONTAL);

	m_preview_scroll = new wxScrolledWindow(this, wxID_ANY, wxDefaultPosition, wxSize(460, 460),
		wxHSCROLL | wxVSCROLL | wxBORDER_SUNKEN);
	m_preview_scroll->SetScrollRate(8, 8);
	auto* preview_sizer = new wxBoxSizer(wxVERTICAL);
	m_preview_bmp = new wxStaticBitmap(m_preview_scroll, wxID_ANY, wxNullBitmap);
	preview_sizer->Add(m_preview_bmp, 0, wxALL, 0);
	m_preview_scroll->SetSizer(preview_sizer);
	top->Add(m_preview_scroll, 1, wxEXPAND | wxALL, 6);

	auto* right = new wxBoxSizer(wxVERTICAL);
	right->Add(new wxStaticText(this, wxID_ANY,
		wxString::Format("Tiles: %dx%d, %d bpp", m_tile_w, m_tile_h, m_bpp)), 0, wxALL, 6);

	if (mapSummary.empty())
	{
		auto* geo = new wxFlexGridSizer(2, 4, 4);
		geo->AddGrowableCol(1, 1);
		geo->Add(new wxStaticText(this, wxID_ANY, "Tile count"), 0, wxALIGN_CENTER_VERTICAL);
		m_count = new wxSpinCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
			wxSP_ARROW_KEYS, 1, max_tiles, max_tiles);
		m_count->Enable(!fixedCount);
		geo->Add(m_count, 1, wxEXPAND);
		right->Add(geo, 0, wxEXPAND | wxALL, 6);
	}
	else
	{
		auto* summary = new wxStaticText(this, wxID_ANY, mapSummary);
		summary->Wrap(310);
		right->Add(summary, 0, wxALL, 6);
	}

	right->Add(new wxStaticLine(this, wxID_ANY), 0, wxEXPAND | wxALL, 6);

	right->Add(new wxStaticText(this, wxID_ANY, "Palette"), 0, wxLEFT | wxTOP, 6);
	m_action = new wxChoice(this, wxID_ANY);
	m_action->Append("Use existing colours");
	m_action->Append("Replace editable colours from PNG");
	const auto rooms = game.GetRoomData();
	if (rooms) m_action->Append("Add a new room palette from PNG");
	m_action->SetSelection(Keep);
	right->Add(m_action, 0, wxEXPAND | wxALL, 6);

	m_target = new wxChoice(this, wxID_ANY);
	m_palettes.push_back(current);
	m_target->Append(wxString(current->GetName()) + " (current)");
	if (rooms)
	{
		const auto& palettes = rooms->GetRoomPalettes();
		for (size_t i = 0; i < palettes.size(); ++i)
		{
			if (palettes[i] == current) continue;
			m_palettes.push_back(palettes[i]);
			wxString label(rooms->GetRoomPaletteDisplayName(static_cast<uint8_t>(i)));
			Palette candidate(*palettes[i]->GetData());
			if (IndexedTilesetImport::CopyColours(image, tiles, candidate) &&
			    candidate.GetBytes() == palettes[i]->GetData()->GetBytes())
				label += " (matches PNG)";
			m_target->Append(label);
		}
	}
	m_target->SetSelection(0);
	right->Add(m_target, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
	m_name = new wxTextCtrl(this, wxID_ANY);
	m_name->SetHint("New palette name (optional)");
	right->Add(m_name, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
	m_info = new wxStaticText(this, wxID_ANY, "", wxDefaultPosition, wxSize(310, 56), wxST_NO_AUTORESIZE);
	right->Add(m_info, 0, wxEXPAND | wxALL, 6);
	right->Add(new wxStaticText(this, wxID_ANY, "PNG palette"), 0, wxLEFT, 6);
	Colours source{};
	for (size_t i = 0; i < std::min(source.size(), image.palette.size()); ++i)
	{
		Palette::Colour colour;
		colour.FromRGB(image.palette[i]);
		source[i] = colour.GetGenesis();
	}
	right->Add(new wxStaticBitmap(this, wxID_ANY, MakeSwatchBitmap(source)), 0, wxALL, 6);
	right->Add(new wxStaticText(this, wxID_ANY, "Result"), 0, wxLEFT, 6);
	m_sel_swatch = new wxStaticBitmap(this, wxID_ANY, wxNullBitmap);
	right->Add(m_sel_swatch, 0, wxALL, 6);
	m_action->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { RebuildPreview(); });
	m_target->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { RebuildPreview(); });

	right->AddStretchSpacer(1);
	top->Add(right, 0, wxEXPAND | wxALL, 6);
	outer->Add(top, 1, wxEXPAND);
	outer->Add(CreateSeparatedButtonSizer(wxOK | wxCANCEL), 0, wxEXPAND | wxALL, 8);
	SetSizerAndFit(outer);
	SetMinSize(wxSize(720, 520));

	if (m_count)
	{
		m_count->Bind(wxEVT_SPINCTRL, [this](wxSpinEvent&) { RebuildPreview(); });
		m_count->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { RebuildPreview(); });
	}
	RebuildPreview();
	CentreOnParent();
}

int TilesetImportDialog::ChooseZoom() const
{
	const int w = static_cast<int>(m_image.width);
	const int h = static_cast<int>(m_image.height);
	int z = 1;
	while (z < 4 && w * (z + 1) <= 512 && h * (z + 1) <= 512)
	{
		++z;
	}
	return z;
}

wxBitmap TilesetImportDialog::MakeSheetBitmap(const std::array<uint16_t, 16>& pal, int zoom) const
{
	const int w = static_cast<int>(m_image.width);
	const int h = static_cast<int>(m_image.height);
	const uint8_t mask = static_cast<uint8_t>((1u << m_bpp) - 1);
	wxImage img(std::max(1, w), std::max(1, h));
	unsigned char* d = img.GetData();
	for (int y = 0; y < h; ++y)
	{
		for (int x = 0; x < w; ++x)
		{
			// A 4bpp tileset masks to 0-15; clamp so a higher bit depth cannot index past the
			// 16-entry preview palette.
			const uint8_t v = static_cast<uint8_t>(std::min<uint32_t>(
				m_image.pixels[static_cast<std::size_t>(y) * w + x] & mask, 15u));
			unsigned char r, g, b;
			if (v == 0)
			{
				const bool light = (((x / 4) + (y / 4)) & 1) != 0;
				r = g = b = light ? 210 : 170;
			}
			else
			{
				const wxColour c = GenesisToWx(pal[v]);
				r = c.Red();
				g = c.Green();
				b = c.Blue();
			}
			const std::size_t o = (static_cast<std::size_t>(y) * w + x) * 3;
			d[o] = r;
			d[o + 1] = g;
			d[o + 2] = b;
		}
	}
	if (zoom > 1)
	{
		img = img.Scale(w * zoom, h * zoom, wxIMAGE_QUALITY_NEAREST);
	}
	return wxBitmap(img);
}

wxBitmap TilesetImportDialog::MakeSwatchBitmap(const std::array<uint16_t, 16>& pal) const
{
	const int sq = 16;
	wxBitmap bmp(sq * 16 + 1, sq + 1);
	wxMemoryDC dc(bmp);
	dc.SetBackground(*wxWHITE_BRUSH);
	dc.Clear();
	dc.SetPen(*wxBLACK_PEN);
	for (int i = 0; i < 16; ++i)
	{
		if (i == 0)
		{
			dc.SetBrush(wxBrush(wxColour(210, 210, 210)));
			dc.DrawRectangle(i * sq, 0, sq + 1, sq + 1);
			dc.SetBrush(wxBrush(wxColour(170, 170, 170)));
			dc.DrawRectangle(i * sq, 0, sq / 2, sq / 2);
			dc.DrawRectangle(i * sq + sq / 2, sq / 2, sq / 2, sq / 2);
			dc.SetBrush(*wxTRANSPARENT_BRUSH);
			dc.DrawRectangle(i * sq, 0, sq + 1, sq + 1);
		}
		else
		{
			dc.SetBrush(wxBrush(GenesisToWx(pal[i])));
			dc.DrawRectangle(i * sq, 0, sq + 1, sq + 1);
		}
	}
	dc.SelectObject(wxNullBitmap);
	return bmp;
}

void TilesetImportDialog::RebuildPreview()
{
	if (m_updating || !m_preview_bmp)
	{
		return;
	}
	m_updating = true;

	const int cols = static_cast<int>(m_image.width) / m_tile_w;
	const int rows = static_cast<int>(m_image.height) / m_tile_h;
	const int total = std::max(1, cols * rows);
	const int count = m_count ? std::min(m_count->GetValue(), total) : total;
	const auto action = m_action->GetSelection();
	m_target->Enable(action != Create);
	m_name->Enable(action == Create);
	Palette preview = action == Create ? Palette("New", Palette::Type::ROOM)
		: Palette(*m_palettes.at(m_target->GetSelection())->GetData());
	if (action == Create) preview.Clear();
	const unsigned copied = action == Keep ? 0 : IndexedTilesetImport::CopyColours(m_image, m_tiles, preview);
	const auto pal = IndexedTilesetImport::Preview(m_tiles, preview);
	if (action == Keep)
		m_info->SetLabel("Palette colours will stay unchanged.");
	else if (!copied)
		m_info->SetLabel("No PNG entries match editable slots in this palette.");
	else
		m_info->SetLabel(wxString::Format("%u editable colours will be imported. ", copied) +
			(action == Replace ? "This affects all uses of this palette." : "Room assignments stay unchanged."));
	m_info->Wrap(310);
	FindWindow(wxID_OK)->Enable(action == Keep || copied > 0);
	Layout();
	const int zoom = ChooseZoom();

	wxBitmap bmp = MakeSheetBitmap(pal, zoom);
	if (cols > 0 && rows > 0)
	{
		wxMemoryDC dc(bmp);
		dc.SetPen(wxPen(wxColour(0, 128, 255)));
		for (int c = 0; c <= cols; ++c)
		{
			dc.DrawLine(c * m_tile_w * zoom, 0, c * m_tile_w * zoom, rows * m_tile_h * zoom);
		}
		for (int r = 0; r <= rows; ++r)
		{
			dc.DrawLine(0, r * m_tile_h * zoom, cols * m_tile_w * zoom, r * m_tile_h * zoom);
		}
		dc.SetPen(wxPen(wxColour(220, 40, 40)));
		for (int i = count; i < total; ++i)
		{
			const int c = i % cols, r = i / cols;
			const int x0 = c * m_tile_w * zoom, y0 = r * m_tile_h * zoom;
			const int x1 = (c + 1) * m_tile_w * zoom, y1 = (r + 1) * m_tile_h * zoom;
			dc.DrawLine(x0, y0, x1, y1);
			dc.DrawLine(x0, y1, x1, y0);
		}
		dc.SelectObject(wxNullBitmap);
	}

	m_preview_bmp->SetBitmap(bmp);
	m_preview_bmp->SetSize(bmp.GetWidth(), bmp.GetHeight());
	m_preview_scroll->SetVirtualSize(bmp.GetWidth(), bmp.GetHeight());
	if (m_sel_swatch)
	{
		m_sel_swatch->SetBitmap(MakeSwatchBitmap(pal));
	}
	m_preview_scroll->Layout();
	m_updating = false;
}
