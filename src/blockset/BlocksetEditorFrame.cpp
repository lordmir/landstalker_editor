#include <charconv>
#include <fstream>
#include <blockset/BlocksetEditorFrame.h>

#include <rooms/BlocksetManagerDialog.h>

enum MENU_IDS
{
	ID_FILE_EXPORT_CBS = 20000,
	ID_FILE_EXPORT_CSV,
	ID_FILE_EXPORT_PNG,
	ID_FILE_IMPORT_CBS,
	ID_FILE_IMPORT_CSV,
	ID_EDIT,
	ID_EDIT_BLOCKSETS,
	ID_EDIT_SEP,
	ID_EDIT_UNDO,
	ID_EDIT_REDO,
	ID_EDIT_SEP2,
	ID_EDIT_CUT,
	ID_EDIT_COPY,
	ID_EDIT_PASTE,
	ID_EDIT_SWAP,
	ID_EDIT_CLEAR,
	ID_VIEW,
	ID_VIEW_TOGGLE_GRIDLINES,
	ID_VIEW_TOGGLE_TILE_NOS,
	ID_VIEW_TOGGLE_ALPHA,
	ID_TOOLS,
	ID_TOOLS_TILES,
	ID_TOOLS_TOOLBAR,
	ID_TOOLS_TOOLS_TOOLBAR,
	ID_TOOLS_SEP,
	ID_TOOLS_BLOCK_SELECT,
	ID_TOOLS_TILE_SELECT,
	ID_TOOLS_TILE_DRAW,
	ID_TOOLS_BOX_SELECT,
	ID_TOOLS_LINE,
	ID_TOOLS_RECT_FILLED,
	ID_TOOLS_RECT_OUTLINE,
	ID_TOOLS_CIRCLE_FILLED,
	ID_TOOLS_CIRCLE_OUTLINE,
	ID_TOOLS_FILL,
	ID_TOGGLE_GRIDLINES = 30000,
	ID_TOGGLE_TILE_NUMBERS,
	ID_TOGGLE_ALPHA,
	ID_CUT,
	ID_COPY,
	ID_PASTE,
	ID_SWAP,
	ID_CLEAR,
	ID_INSERT_BLOCK_BEFORE,
	ID_INSERT_BLOCK_AFTER,
	ID_DELETE_BLOCK,
	ID_HFLIP_TILE,
	ID_VFLIP_TILE,
	ID_TOGGLE_TILE_PRIORITY,
	ID_BLOCK_SELECT,
	ID_TILE_SELECT,
	ID_PENCIL,
	ID_BOX_SELECT,
	ID_LINE,
	ID_RECT_FILLED,
	ID_RECT_OUTLINE,
	ID_CIRCLE_FILLED,
	ID_CIRCLE_OUTLINE,
	ID_FILL,
	ID_ZOOM,
	ID_PALETTE_SELECT,
	ID_TILE_UP,
	ID_TILE_DOWN,
	ID_TILE_LEFT,
	ID_TILE_RIGHT,
	ID_BLOCK_UP,
	ID_BLOCK_DOWN,
	ID_BLOCK_LEFT,
	ID_BLOCK_RIGHT,
	ID_CLEAR_SELECTION,
	ID_SELECT_TILE,
	ID_DRAW_TILE
};

wxBEGIN_EVENT_TABLE(BlocksetEditorFrame, EditorFrame)
EVT_KEY_DOWN(BlocksetEditorFrame::OnKeyPress)
EVT_SLIDER(ID_ZOOM, BlocksetEditorFrame::OnZoomChange)
EVT_TOOL(wxID_ANY, BlocksetEditorFrame::OnButtonClicked)
EVT_COMBOBOX(ID_PALETTE_SELECT, BlocksetEditorFrame::OnPaletteSelect)
EVT_COMMAND(wxID_ANY, EVT_BLOCK_SELECT, BlocksetEditorFrame::OnBlockSelect)
EVT_COMMAND(wxID_ANY, EVT_BLOCK_HOVER, BlocksetEditorFrame::OnBlockHover)
EVT_COMMAND(wxID_ANY, EVT_TILESET_SELECT, BlocksetEditorFrame::OnTileSelect)
EVT_COMMAND(wxID_ANY, EVT_TILE_SELECT, BlocksetEditorFrame::OnTileSelect)
wxEND_EVENT_TABLE()

BlocksetEditorFrame::BlocksetEditorFrame(wxWindow* parent, ImageList* imglst)
	: EditorFrame(parent, wxID_ANY, imglst)
{
	m_mgr.SetManagedWindow(this);

	m_editor = new BlocksetEditorCtrl(this);
	m_tileset = new TilesetEditor(this);

	// add the panes to the manager
	m_mgr.SetDockSizeConstraint(0.4, 0.4);
	m_mgr.AddPane(m_tileset, wxAuiPaneInfo().Right().Layer(1).MinSize(100, 100).BestSize(450, 450).FloatingSize(450, 450).Caption("Tiles"));
	m_mgr.AddPane(m_editor, wxAuiPaneInfo().CenterPane());

	// tell the manager to "commit" all the changes just made
	m_mgr.Update();
	UpdateUI();
	FireEvent(EVT_PROPERTIES_UPDATE);

	m_editor->Bind(wxEVT_KEY_DOWN, &BlocksetEditorFrame::OnKeyPress, this);
	m_tileset->Bind(wxEVT_KEY_DOWN, &BlocksetEditorFrame::OnKeyPress, this);
}

BlocksetEditorFrame::~BlocksetEditorFrame()
{
	m_mgr.UnInit();
}

void BlocksetEditorFrame::Open(const std::string& blockset_name)
{
	if (!m_gd || !m_editor->Open(blockset_name)) return;
	m_blocks = m_gd->GetRoomData()->GetBlockset(blockset_name);
	m_tiles = m_gd->GetRoomData()->GetTileset(m_blocks->GetTileset());
	m_tileset->Open(m_tiles->GetData());
	m_tileswap = m_blockswap = -1;
	SetActivePalette(m_editor->GetActivePalette());
	m_palette_list.Clear();
	m_palette_vec.clear();
	InitPaletteList();
	if (m_palette_select) m_palette_select->Set(m_palette_vec);
	UpdateUI();
	FireEvent(EVT_PROPERTIES_UPDATE);
}

void BlocksetEditorFrame::SetGameData(std::shared_ptr<Landstalker::GameData> gd)
{
	if (m_gd && gd != m_gd) ClearGameData();
	m_editor->SetGameData(gd);
	m_tileset->SetGameData(gd);
	m_gd = gd;
	UpdateUI();
	FireEvent(EVT_PROPERTIES_UPDATE);
}

void BlocksetEditorFrame::ClearGameData()
{
	m_editor->ClearGameData();
	m_tileset->SetGameData(nullptr);
	m_blocks.reset();
	m_tiles.reset();
	m_palette.reset();
	m_palette_list.Clear();
	m_palette_vec.clear();
	m_tileclipboard.reset();
	m_blockclipboard.reset();
	m_tileswap = m_blockswap = -1;
	m_gd.reset();
}

void BlocksetEditorFrame::SetActivePalette(const std::string& name)
{
	if (!m_gd || !m_blocks) return;
	auto palette = m_gd->GetPalette(name);
	if (!palette || !palette->GetData() || !palette->GetData()->ColourInRange(15)) return;
	m_editor->SetActivePalette(name);
	m_tileset->SetActivePalette(name);
	m_palette = palette;
}

void BlocksetEditorFrame::SetDrawTile(const Landstalker::Tile& tile)
{
	m_editor->SetDrawTile(tile);
	FireEvent(EVT_STATUSBAR_UPDATE);
}

void BlocksetEditorFrame::CycleDrawTile(int delta)
{
	auto tile = m_editor->GetDrawTile();
	tile.SetIndex(static_cast<uint16_t>(((tile.GetIndex() + delta) % 1024 + 1024) % 1024));
	SetDrawTile(tile);
	// Track the tiles pane selection; out-of-range indices simply have no cell to select.
	m_tileset->SelectTile(tile.GetIndex());
}

void BlocksetEditorFrame::Redraw()
{
	m_editor->RedrawTiles();
}

void BlocksetEditorFrame::RedrawTiles(int index) const
{
	m_editor->RedrawTiles(index);
	m_tileset->RedrawTiles(index);
}

void BlocksetEditorFrame::InitMenu(wxMenuBar& menu, ImageList& ilist) const
{
	auto* parent = m_mgr.GetManagedWindow();

	ClearMenu(menu);
	auto& fileMenu = *menu.GetMenu(menu.FindMenu("File"));
	AddMenuItem(fileMenu, 0, ID_FILE_EXPORT_CBS, "Export Blockset as Binary...");
	AddMenuItem(fileMenu, 1, ID_FILE_EXPORT_CSV, "Export Blockset as CSV...");
	AddMenuItem(fileMenu, 2, ID_FILE_EXPORT_PNG, "Export Blockset as PNG...");
	AddMenuItem(fileMenu, 3, ID_FILE_IMPORT_CBS, "Import Blockset from Binary...");
	AddMenuItem(fileMenu, 4, ID_FILE_IMPORT_CSV, "Import Blockset from CSV...");
	auto& editMenu = AddMenu(menu, 1, ID_EDIT, "Edit");
	// Separated from the block-level commands below it: this one manages the list of
	// blocksets, the rest edit the blocks inside the one being viewed.
	AddMenuItem(editMenu, 0, ID_EDIT_BLOCKSETS, "Blocksets...\tF10");
	AddMenuItem(editMenu, 1, ID_EDIT_SEP, "", wxITEM_SEPARATOR);
	AddMenuItem(editMenu, 2, ID_EDIT_UNDO, "Undo\tCtrl+Z");
	AddMenuItem(editMenu, 3, ID_EDIT_REDO, "Redo\tCtrl+Y");
	AddMenuItem(editMenu, 4, ID_EDIT_SEP2, "", wxITEM_SEPARATOR);
	AddMenuItem(editMenu, 5, ID_EDIT_CUT, "Cut");
	AddMenuItem(editMenu, 6, ID_EDIT_COPY, "Copy");
	AddMenuItem(editMenu, 7, ID_EDIT_PASTE, "Paste");
	AddMenuItem(editMenu, 8, ID_EDIT_SWAP, "Swap");
	AddMenuItem(editMenu, 9, ID_EDIT_CLEAR, "Clear");
	auto& viewMenu = AddMenu(menu, 2, ID_VIEW, "View");
	AddMenuItem(viewMenu, 0, ID_VIEW_TOGGLE_GRIDLINES, "Gridlines", wxITEM_CHECK);
	AddMenuItem(viewMenu, 1, ID_VIEW_TOGGLE_TILE_NOS, "Tile Numbers", wxITEM_CHECK);
	AddMenuItem(viewMenu, 2, ID_VIEW_TOGGLE_ALPHA, "Show Alpha as Black", wxITEM_CHECK);
	auto& toolsMenu = AddMenu(menu, 3, ID_TOOLS, "Tools");
	AddMenuItem(toolsMenu, 0, ID_TOOLS_TILES, "Tiles Pane", wxITEM_CHECK);
	AddMenuItem(toolsMenu, 1, ID_TOOLS_TOOLBAR, "Blockset Toolbar", wxITEM_CHECK);
	AddMenuItem(toolsMenu, 2, ID_TOOLS_TOOLS_TOOLBAR, "Tools Toolbar", wxITEM_CHECK);
	AddMenuItem(toolsMenu, 3, ID_TOOLS_SEP, "", wxITEM_SEPARATOR);
	AddMenuItem(toolsMenu, 4, ID_TOOLS_BLOCK_SELECT, "Block Select Mode", wxITEM_RADIO);
	AddMenuItem(toolsMenu, 5, ID_TOOLS_TILE_SELECT, "Tile Select Mode", wxITEM_RADIO);
	AddMenuItem(toolsMenu, 6, ID_TOOLS_BOX_SELECT, "Box Select Mode", wxITEM_RADIO);
	AddMenuItem(toolsMenu, 7, ID_TOOLS_TILE_DRAW, "Tile Draw Mode", wxITEM_RADIO);
	AddMenuItem(toolsMenu, 8, ID_TOOLS_LINE, "Draw Line Mode", wxITEM_RADIO);
	AddMenuItem(toolsMenu, 9, ID_TOOLS_RECT_FILLED, "Draw Filled Rectangle Mode", wxITEM_RADIO);
	AddMenuItem(toolsMenu, 10, ID_TOOLS_RECT_OUTLINE, "Draw Outlined Rectangle Mode", wxITEM_RADIO);
	AddMenuItem(toolsMenu, 11, ID_TOOLS_CIRCLE_FILLED, "Draw Filled Circle Mode", wxITEM_RADIO);
	AddMenuItem(toolsMenu, 12, ID_TOOLS_CIRCLE_OUTLINE, "Draw Outlined Circle Mode", wxITEM_RADIO);
	AddMenuItem(toolsMenu, 13, ID_TOOLS_FILL, "Fill Mode", wxITEM_RADIO);

	wxAuiToolBar* toolbar = new wxAuiToolBar(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxAUI_TB_DEFAULT_STYLE | wxAUI_TB_HORIZONTAL);

	// Same IDs as the Edit menu entries, so they share the handler and enable state.
	toolbar->AddTool(ID_EDIT_UNDO, "Undo", ilist.GetImage("undo"), "Undo (Ctrl+Z)");
	toolbar->AddTool(ID_EDIT_REDO, "Redo", ilist.GetImage("redo"), "Redo (Ctrl+Y)");
	toolbar->AddSeparator();
	toolbar->AddTool(ID_TOGGLE_GRIDLINES, "Toggle Gridlines", ilist.GetImage("gridlines"), "Toggle Gridlines", wxITEM_CHECK);
	toolbar->AddTool(ID_TOGGLE_TILE_NUMBERS, "Toggle Tile Numbers", ilist.GetImage("tile_nums"), "Toggle Tile Numbers", wxITEM_CHECK);
	toolbar->AddTool(ID_TOGGLE_ALPHA, "Toggle Alpha", ilist.GetImage("alpha"), "Toggle Alpha", wxITEM_CHECK);
	toolbar->AddSeparator();
	toolbar->AddTool(ID_CUT, "Cut", ilist.GetImage("cut"), "Cut");
	toolbar->AddTool(ID_COPY, "Copy", ilist.GetImage("copy"), "Copy");
	toolbar->AddTool(ID_PASTE, "Paste", ilist.GetImage("paste"), "Paste");
	toolbar->AddTool(ID_SWAP, "Swap", ilist.GetImage("swap"), "Swap");
	toolbar->AddTool(ID_CLEAR, "Clear", ilist.GetImage("delete"), "Clear");
	toolbar->AddSeparator();
	toolbar->AddTool(ID_INSERT_BLOCK_BEFORE, "Insert Block Before", ilist.GetImage("insert_before"), "Insert Block Before");
	toolbar->AddTool(ID_INSERT_BLOCK_AFTER, "Insert Block After", ilist.GetImage("insert_after"), "Insert Block After");
	toolbar->AddTool(ID_DELETE_BLOCK, "Delete Block", ilist.GetImage("delete_tile"), "Delete Block");
	toolbar->AddSeparator();
	toolbar->AddTool(ID_HFLIP_TILE, "Horizontally Flip Tile", ilist.GetImage("hflip"), "Horizontally Flip Tile");
	toolbar->AddTool(ID_VFLIP_TILE, "Vertically Flip Tile", ilist.GetImage("vflip"), "Vertically Flip Tile");
	toolbar->AddTool(ID_TOGGLE_TILE_PRIORITY, "Toggle Tile Priority", ilist.GetImage("priority"), "Toggle Tile Priority");
	toolbar->AddSeparator();
	toolbar->AddLabel(wxID_ANY, "Zoom:");
	m_zoomslider = new wxSlider(toolbar, ID_ZOOM, m_editor->GetPixelSize(), 1, 8, wxDefaultPosition, wxSize(80, wxDefaultCoord));
	toolbar->AddControl(m_zoomslider, "Zoom");
	m_palette_select = new wxComboBox(toolbar, ID_PALETTE_SELECT, "", wxDefaultPosition, wxDefaultSize, {}, wxCB_DROPDOWN | wxCB_READONLY);
	toolbar->SetToolBitmapSize(wxSize(16, 16));
	toolbar->AddLabel(wxID_ANY, "Palette:");
	toolbar->AddControl(m_palette_select, "Palette");

	AddToolbar(m_mgr, *toolbar, "Blockset", "Blockset Tools", wxAuiPaneInfo().ToolbarPane().Top().Row(1).Position(1));

	// Check items with the exclusivity managed in UpdateUI, matching the tileset editor's
	// tools toolbar: wxAuiToolBar cannot untoggle a radio item programmatically.
	wxAuiToolBar* tools_tb = new wxAuiToolBar(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxAUI_TB_DEFAULT_STYLE | wxAUI_TB_VERTICAL);
	tools_tb->SetToolBitmapSize(wxSize(16, 16));
	tools_tb->AddTool(ID_BLOCK_SELECT, "Block Select", ilist.GetImage("sel_block"), "Block Select", wxITEM_CHECK);
	tools_tb->AddTool(ID_TILE_SELECT, "Tile Select", ilist.GetImage("sel_tile"), "Tile Select", wxITEM_CHECK);
	tools_tb->AddTool(ID_BOX_SELECT, "Select Tiles", ilist.GetImage("select_rect"),
		"Select Tiles (drag to move, Shift+drag to copy, Ctrl+drag to stamp, Ctrl+C/X/V, Ctrl+H/E/P to toggle flips/priority)", wxITEM_CHECK);
	tools_tb->AddTool(ID_PENCIL, "Draw Tiles", ilist.GetImage("pencil"), "Draw Tiles", wxITEM_CHECK);
	tools_tb->AddTool(ID_LINE, "Draw Line", ilist.GetImage("line"), "Draw Line", wxITEM_CHECK);
	tools_tb->AddTool(ID_RECT_FILLED, "Draw Filled Rectangle", ilist.GetImage("rect_filled"), "Draw Filled Rectangle", wxITEM_CHECK);
	tools_tb->AddTool(ID_RECT_OUTLINE, "Draw Outlined Rectangle", ilist.GetImage("rect_outline"), "Draw Outlined Rectangle", wxITEM_CHECK);
	tools_tb->AddTool(ID_CIRCLE_FILLED, "Draw Filled Circle", ilist.GetImage("circle_filled"), "Draw Filled Circle", wxITEM_CHECK);
	tools_tb->AddTool(ID_CIRCLE_OUTLINE, "Draw Outlined Circle", ilist.GetImage("circle_outline"), "Draw Outlined Circle", wxITEM_CHECK);
	tools_tb->AddTool(ID_FILL, "Fill", ilist.GetImage("fill"), "Fill", wxITEM_CHECK);
	AddToolbar(m_mgr, *tools_tb, "Tools", "Tools", wxAuiPaneInfo().ToolbarPane().Left().Row(1).Position(1));

	InitPaletteList();
	if (m_palette_select != nullptr)
	{
		m_palette_select->Clear();
		m_palette_select->Append(m_palette_vec);
	}

	if (m_palette_select != nullptr && m_palette != nullptr)
	{
		m_palette_select->SetStringSelection(m_palette->GetName());
	}
	UpdateUI();
	m_mgr.Update();
}

void BlocksetEditorFrame::OnMenuClick(wxMenuEvent& evt)
{
	if (evt.GetId() < ID_FILE_EXPORT_CBS || evt.GetId() > ID_DRAW_TILE)
	{
		evt.Skip();
		return;
	}
	try
	{
		RunCommand(evt.GetId());
	}
	catch (const std::exception& err)
	{
		wxMessageBox(wxString::FromUTF8(err.what()), "Blockset editor", wxOK | wxICON_ERROR, this);
	}
}

void BlocksetEditorFrame::ClearMenu(wxMenuBar& menu) const
{
	// The toolbar destructor deletes these, but doesn't clear the pointer
	m_palette_select = nullptr;
	m_zoomslider = nullptr;
	EditorFrame::ClearMenu(menu);
}

void BlocksetEditorFrame::ExportBin(const std::string& filename) const
{
	if (!m_blocks) throw std::runtime_error("No blockset selected.");
	Landstalker::ByteVector bytes(UINT16_MAX);
	auto sz = Landstalker::BlocksetCmp::Encode(*m_blocks->GetData(), bytes.data(), bytes.size());
	std::ofstream fs(filename, std::ios::binary);
	fs.write(reinterpret_cast<const char*>(bytes.data()), sz);
	fs.close();
	if (!fs) throw std::runtime_error("Unable to write CBS file.");
}

void BlocksetEditorFrame::ExportPng(const std::string& filename) const
{
	if (!m_blocks || m_blocks->GetData()->empty() || !m_palette || !m_tiles) throw std::runtime_error("No blockset or palette selected.");
	int width = std::min<int>(16, m_blocks->GetData()->size());
	int height = std::max<int>(1, (m_blocks->GetData()->size() + 15) / 16);
	int blockwidth = Landstalker::MapBlock::GetBlockWidth() * m_tiles->GetData()->GetTileWidth();
	int blockheight = Landstalker::MapBlock::GetBlockHeight() * m_tiles->GetData()->GetTileHeight();
	int pixelwidth = blockwidth * width;
	int pixelheight = blockheight * height;
	ImageBufferWx buf(pixelwidth, pixelheight);
	std::size_t i = 0;
	for (int y = 0; y < pixelheight; y += blockheight)
	{
		for (int x = 0; x < pixelwidth; x += blockwidth, ++i)
		{
			if (i < m_blocks->GetData()->size())
			{
				buf.InsertBlock(x, y, 0, m_blocks->GetData()->at(i), *m_tiles->GetData());
			}
		}
	}
	if (!buf.WritePNG(filename, {m_palette->GetData()}, true)) throw std::runtime_error("Unable to write PNG file.");
}

void BlocksetEditorFrame::ExportCsv(const std::string& filename) const
{
	if (!m_blocks) throw std::runtime_error("No blockset selected.");
	std::ofstream fs(filename, std::ios::out | std::ios::trunc);

	for (std::size_t y = 0; y < m_blocks->GetData()->size(); ++y)
	{
		for (std::size_t x = 0; x < 4; ++x)
		{
			fs << Landstalker::StrPrintf("0x%04X", m_blocks->GetData()->at(y).GetTile(x).GetTileValue());
			if (x == 3)
			{
				fs << '\n';
			}
			else
			{
				fs << ",";
			}
		}
	}
	fs.close();
	if (!fs) throw std::runtime_error("Unable to write CSV file.");
}

void BlocksetEditorFrame::ApplyImport(Landstalker::Blockset blocks)
{
	if (!m_editor->ReplaceBlocks(std::move(blocks)))
		throw std::runtime_error("Select a blockset and import between 1 and 16383 blocks.");
	m_tileswap = m_blockswap = -1;
	UpdateUI();
	FireEvent(EVT_PROPERTIES_UPDATE);
}

void BlocksetEditorFrame::ImportBin(const std::string& filename)
{
	std::ifstream fs(filename, std::ios::binary | std::ios::ate);
	const std::streamoff size = fs.tellg();
	if (size < 2 || size > UINT16_MAX) throw std::runtime_error("Missing or invalid CBS file.");
	Landstalker::ByteVector bytes(size);
	fs.seekg(0);
	if (!fs.read(reinterpret_cast<char*>(bytes.data()), size)) throw std::runtime_error("Unable to read CBS file.");
	Landstalker::Blockset blocks;
	Landstalker::BlocksetCmp::Decode(bytes.data(), bytes.size(), blocks);
	ApplyImport(std::move(blocks));
}

void BlocksetEditorFrame::ImportCsv(const std::string& filename)
{
	std::ifstream fs(filename);
	if (!fs) throw std::runtime_error("Unable to open CSV file.");
	Landstalker::Blockset blocks;
	std::string row;
	while (std::getline(fs, row))
	{
		if (blocks.size() >= (UINT16_MAX - 1) / 4) throw std::runtime_error("Too many blocks.");
		std::istringstream ss(row);
		std::vector<Landstalker::Tile> tiles(4);
		const auto invalid = [&] { return std::runtime_error("Invalid block on CSV line " + std::to_string(blocks.size() + 1)); };
		if (std::count(row.begin(), row.end(), ',') != 3) throw invalid();
		for (auto& tile : tiles)
		{
			std::string cell;
			if (!std::getline(ss, cell, ',')) throw invalid();
			auto first = cell.find_first_not_of(" \t\r");
			if (first == std::string::npos) throw invalid();
			const auto end = cell.find_last_not_of(" \t\r") + 1;
			int base = 10;
			if (cell[first] == '$') { ++first; base = 16; }
			else if (cell.compare(first, 2, "0x") == 0 || cell.compare(first, 2, "0X") == 0)
			{
				first += 2;
				base = 16;
			}
			uint16_t value = 0;
			auto result = std::from_chars(cell.data() + first, cell.data() + end, value, base);
			if (result.ec != std::errc() || result.ptr != cell.data() + end || (value & 0x6000)) throw invalid();
			tile = Landstalker::Tile(value);
		}
		blocks.emplace_back(tiles.cbegin(), tiles.cend());
	}
	if (fs.bad()) throw std::runtime_error("Unable to read CSV file.");
	ApplyImport(std::move(blocks));
}

void BlocksetEditorFrame::InitProperties(wxPropertyGridManager& props) const
{
	if (ArePropsInitialised() == false)
	{
		props.GetGrid()->Clear();
		props.Append(new wxPropertyCategory("Main", "M"));
		props.Append(new wxStringProperty("Name", "Name", ""))->Enable(false);
		props.Append(new wxStringProperty("Tileset", "Tileset", ""))->Enable(false);
		props.Append(new wxStringProperty("Primary Blockset", "Primary Blockset", ""))->Enable(false);
		props.Append(new wxEnumProperty("Palette", "Palette", m_palette_list));
		props.Append(new wxIntProperty("Block Count", "Block Count", 0))->Enable(false);
		props.Append(new wxStringProperty("Start Address", "Start Address", "0x000000"))->Enable(false);
		props.Append(new wxStringProperty("End Address", "End Address", "0x000000"))->Enable(false);
		props.Append(new wxFileProperty("Filename", "Filename", "untitled.cbs"))->Enable(false);
		props.Append(new wxStringProperty("Original Size", "Original Size", "0 bytes"))->Enable(false);
		props.Append(new wxStringProperty("Uncompressed Size", "Uncompressed Size", "0 bytes"))->Enable(false);
		RefreshProperties(props);
	}
	EditorFrame::InitProperties(props);
}

void BlocksetEditorFrame::RefreshProperties(wxPropertyGridManager& props) const
{
	if (m_gd && m_blocks && m_palette)
	{
		InitPaletteList();
		props.GetGrid()->SetPropertyValue("Name", wxString(m_blocks->GetName()));
		props.GetGrid()->SetPropertyValue("Tileset", wxString(m_tiles->GetName()));
		auto primary = m_gd->GetRoomData()->GetBlockset(m_blocks->GetTileset(), m_blocks->GetPrimary(), 0);
		props.GetGrid()->SetPropertyValue("Primary Blockset", wxString(primary ? primary->GetName() : ""));
		props.GetGrid()->GetProperty("Palette")->SetChoices(m_palette_list);
		props.GetGrid()->GetProperty("Palette")->SetValueFromString(m_palette->GetName());
		props.GetGrid()->SetPropertyValue("Block Count", static_cast<int>(m_blocks->GetData()->size()));
		props.GetGrid()->SetPropertyValue("Start Address", wxString(Landstalker::Hex(m_blocks->GetStartAddress())));
		props.GetGrid()->SetPropertyValue("End Address", wxString(Landstalker::Hex(m_blocks->GetEndAddress())));
		props.GetGrid()->SetPropertyValue("Filename", wxString(m_blocks->GetFilename().string()));
		props.GetGrid()->SetPropertyValue("Original Size", wxString::Format("%zu bytes", m_blocks->GetOrigBytes() ? m_blocks->GetOrigBytes()->size() : size_t(0)));
		props.GetGrid()->SetPropertyValue("Uncompressed Size", wxString::Format("%zu bytes", m_blocks->GetData()->size() * 8));
	}
}

void BlocksetEditorFrame::UpdateProperties(wxPropertyGridManager& props) const
{
	EditorFrame::UpdateProperties(props);
	if (ArePropsInitialised() == true)
	{
		RefreshProperties(props);
	}
}

void BlocksetEditorFrame::OnPropertyChange(wxPropertyGridEvent& evt)
{
	wxPGProperty* property = evt.GetProperty();
	if (property == nullptr)
	{
		return;
	}
	if (m_gd == nullptr)
	{
		return;
	}

	const wxString& name = property->GetName();
	if (name == "Palette")
	{
		SetActivePalette(property->GetValueAsString().ToStdString());
		if (m_palette_select) m_palette_select->SetStringSelection(m_editor->GetActivePalette());
	}

	FireEvent(EVT_PROPERTIES_UPDATE);
}

void BlocksetEditorFrame::InitPaletteList() const
{
	if (m_gd && m_palette_list.GetCount() == 0)
	{
		const auto& palettes = m_gd->GetAllPalettes();
		m_palette_vec.reserve(palettes.size());
		m_palette_list.Clear();
		for (const auto& p : palettes)
		{
			if (!p.second || !p.second->GetData() || !p.second->GetData()->ColourInRange(15)) continue;
			m_palette_vec.push_back(p.first);
			m_palette_list.Add(p.first);
		}
	}
}

void BlocksetEditorFrame::OnZoomChange(wxCommandEvent& evt)
{
	if (evt.GetEventObject() != m_zoomslider) return;
	m_editor->SetPixelSize(evt.GetInt());
	FireEvent(EVT_STATUSBAR_UPDATE);
}

void BlocksetEditorFrame::OnButtonClicked(wxCommandEvent& evt)
{
	if (evt.GetId() < ID_FILE_EXPORT_CBS || evt.GetId() > ID_DRAW_TILE) evt.Skip();
	else RunCommand(evt.GetId());
}

void BlocksetEditorFrame::OnPaletteSelect(wxCommandEvent& evt)
{
	if (m_gd == nullptr)
	{
		return;
	}
	if (!m_palette_select || evt.GetEventObject() != m_palette_select) return;
	SetActivePalette(evt.GetString().ToStdString());
	m_palette_select->SetStringSelection(m_editor->GetActivePalette());

	FireEvent(EVT_PROPERTIES_UPDATE);
	evt.Skip();
}

void BlocksetEditorFrame::OnBlockSelect(wxCommandEvent& evt)
{
	UpdateUI();
	FireEvent(EVT_STATUSBAR_UPDATE);
	evt.Skip();
}

void BlocksetEditorFrame::OnBlockHover(wxCommandEvent& evt)
{
	FireEvent(EVT_STATUSBAR_UPDATE);
	evt.Skip();
}

void BlocksetEditorFrame::OnTileSelect(wxCommandEvent& evt)
{
	long tile_id;
	if (m_tiles && evt.GetString().ToLong(&tile_id) && tile_id >= 0 && static_cast<size_t>(tile_id) < m_tiles->GetData()->GetTileCount())
	{
		// Picking a tile arms drawing, but doesn't yank an already-selected shape tool
		// back to the pencil.
		if (!BlocksetEditorCtrl::IsDrawMode(m_editor->GetMode()))
		{
			m_editor->SetMode(BlocksetEditorCtrl::Mode::PENCIL);
			m_tileswap = m_blockswap = -1;
		}
		if (evt.GetEventType() == EVT_TILESET_SELECT) m_editor->SetDrawTile(tile_id);
		m_tileset->SelectTile(tile_id);
		FireEvent(EVT_STATUSBAR_UPDATE);
	}
	UpdateUI();
	evt.Skip();
}

void BlocksetEditorFrame::OnKeyPress(wxKeyEvent& evt)
{
	if (!m_blocks) { evt.Skip(); return; }
	if (evt.GetKeyCode() == WXK_ESCAPE) m_tileswap = m_blockswap = -1;
	// Box-selection shortcuts (Esc, Delete, Ctrl+C/X/V/A, Ctrl+H/E/P) take precedence
	// while that mode is active.
	if (m_editor->HandleKeyDown(evt.GetKeyCode(), evt.GetModifiers()))
	{
		UpdateUI();
		FireEvent(EVT_STATUSBAR_UPDATE);
		return;
	}
	switch (evt.GetKeyCode())
	{
	case WXK_LEFT:
	case 'a':
	case 'A':
		if (m_editor->GetMode() == BlocksetEditorCtrl::Mode::BLOCK_SELECT)
		{
			RunCommand(ID_BLOCK_LEFT);
		}
		else
		{
			RunCommand(ID_TILE_LEFT);
		}
		break;
	case WXK_RIGHT:
	case 'd':
	case 'D':
		if (m_editor->GetMode() == BlocksetEditorCtrl::Mode::BLOCK_SELECT)
		{
			RunCommand(ID_BLOCK_RIGHT);
		}
		else
		{
			RunCommand(ID_TILE_RIGHT);
		}
		break;
	case WXK_UP:
	case 'w':
	case 'W':
		if (m_editor->GetMode() == BlocksetEditorCtrl::Mode::BLOCK_SELECT)
		{
			RunCommand(ID_BLOCK_UP);
		}
		else
		{
			RunCommand(ID_TILE_UP);
		}
		break;
	case WXK_DOWN:
	case 's':
	case 'S':
		if (m_editor->GetMode() == BlocksetEditorCtrl::Mode::BLOCK_SELECT)
		{
			RunCommand(ID_BLOCK_DOWN);
		}
		else
		{
			RunCommand(ID_TILE_DOWN);
		}
		break;
	case WXK_ESCAPE:
		RunCommand(ID_CLEAR_SELECTION);
		break;
	case WXK_DELETE:
		if (evt.GetModifiers() == wxMOD_SHIFT)
		{
			if (m_editor->GetMode() == BlocksetEditorCtrl::Mode::BLOCK_SELECT && m_editor->IsBlockSelectionValid())
			{
				RunCommand(ID_DELETE_BLOCK);
			}
		}
		else
		{
			RunCommand(ID_CLEAR);
		}
		break;
	case WXK_INSERT:
		if (m_editor->GetMode() == BlocksetEditorCtrl::Mode::BLOCK_SELECT)
		{
			if (evt.GetModifiers() == 0 && (!m_editor->GetBlockmapSize() || m_editor->IsBlockSelectionValid()))
			{
				RunCommand(ID_INSERT_BLOCK_BEFORE);
			}
			else if (evt.GetModifiers() == wxMOD_SHIFT && m_editor->IsBlockSelectionValid())
			{
				RunCommand(ID_INSERT_BLOCK_AFTER);
			}
		}
		break;
	case 'p':
	case 'P':
		if (evt.GetModifiers() == wxMOD_CONTROL)
		{
			RunCommand(ID_SWAP);
		}
		else
		{
			RunCommand(ID_TOGGLE_TILE_PRIORITY);
		}
		break;
	case 'v':
	case 'V':
		if (evt.GetModifiers() == wxMOD_CONTROL)
		{
			RunCommand(ID_PASTE);
		}
		else
		{
			RunCommand(ID_VFLIP_TILE);
		}
		break;
	case 'h':
	case 'H':
		RunCommand(ID_HFLIP_TILE);
		break;
	case WXK_SPACE:
		RunCommand(ID_DRAW_TILE);
		break;
	// Cycles the draw tile through all 1024 possible indices, valid or not:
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
	case 'c':
	case 'C':
		if (evt.GetModifiers() == wxMOD_CONTROL)
		{
			RunCommand(ID_COPY);
		}
		else
		{
			RunCommand(ID_SELECT_TILE);
		}
		break;
	case 'x':
	case 'X':
		if (evt.GetModifiers() == wxMOD_CONTROL)
		{
			RunCommand(ID_CUT);
		}
		break;
	case '0':
	case '1':
	case '2':
	case '3':
	case '4':
	case '5':
	case '6':
	case '7':
	case '8':
	case '9':
	case WXK_NUMPAD0:
	case WXK_NUMPAD1:
	case WXK_NUMPAD2:
	case WXK_NUMPAD3:
	case WXK_NUMPAD4:
	case WXK_NUMPAD5:
	case WXK_NUMPAD6:
	case WXK_NUMPAD7:
	case WXK_NUMPAD8:
	case WXK_NUMPAD9:
	{
		int digit = evt.GetKeyCode() >= '0' && evt.GetKeyCode() <= '9' ? evt.GetKeyCode() - '0' : evt.GetKeyCode() - WXK_NUMPAD0;
		int tile = m_tileset->IsSelectionValid() ? m_tileset->GetSelectedTile().GetIndex() * 10 + digit : digit;
		while (tile >= m_tileset->GetTilemapSize() && tile > 0)
		{
			tile %= static_cast<int>(pow(10.0, floor(log10(tile))));
		}
		SetDrawTile(tile);
		m_tileset->SelectTile(tile);
		break;
	}
	case 'b':
	case 'B':
		RunCommand(ID_BLOCK_SELECT);
		break;
	case 't':
	case 'T':
		RunCommand(ID_TILE_SELECT);
		break;
	case 'r':
	case 'R':
		RunCommand(ID_PENCIL);
		break;
	default:
		evt.Skip();
	}
}

void BlocksetEditorFrame::RunCommand(int id)
{
	if (!m_blocks && id != ID_EDIT_BLOCKSETS) return;
	if (m_editor->HasCapture() && id != ID_EDIT_UNDO) return;
	const auto mode = m_editor->GetMode();
	const auto count = m_editor->GetBlockmapSize();
	int t = -1;
	int b = -1;
	if (mode == BlocksetEditorCtrl::Mode::TILE_SELECT && m_editor->IsTileSelectionValid())
	{
		b = m_editor->GetBlockSelection();
		t = m_editor->GetTileSelection();
	}
	else if (BlocksetEditorCtrl::IsDrawMode(mode) && m_editor->IsTileHoverValid())
	{
		b = m_editor->GetBlockHover();
		t = m_editor->GetTileHover();
	}
	switch (id)
	{
	case ID_TOOLS_TILES:
		SetPaneVisibility(m_tileset, !IsPaneVisible(m_tileset));
		break;
	case ID_TOOLS_TOOLBAR:
		SetToolbarVisibility("Blockset", !IsToolbarVisible("Blockset"));
		break;
	case ID_TOOLS_TOOLS_TOOLBAR:
		SetToolbarVisibility("Tools", !IsToolbarVisible("Tools"));
		break;
	case ID_EDIT_UNDO:
		m_editor->Undo();
		break;
	case ID_EDIT_REDO:
		m_editor->Redo();
		break;
	case ID_FILE_EXPORT_CBS:
		OnExportBin();
		break;
	case ID_FILE_EXPORT_CSV:
		OnExportCsv();
		break;
	case ID_FILE_EXPORT_PNG:
		OnExportPng();
		break;
	case ID_FILE_IMPORT_CBS:
		OnImportBin();
		break;
	case ID_FILE_IMPORT_CSV:
		OnImportCsv();
		break;
	case ID_TOGGLE_GRIDLINES:
	case ID_VIEW_TOGGLE_GRIDLINES:
		m_editor->SetBordersEnabled(!m_editor->GetBordersEnabled());
		break;
	case ID_TOGGLE_TILE_NUMBERS:
	case ID_VIEW_TOGGLE_TILE_NOS:
		m_editor->SetTileNumbersEnabled(!m_editor->GetTileNumbersEnabled());
		break;
	case ID_TOGGLE_ALPHA:
	case ID_VIEW_TOGGLE_ALPHA:
		m_editor->SetAlphaEnabled(!m_editor->GetAlphaEnabled());
		break;
	case ID_EDIT_BLOCKSETS:
		ShowBlocksetManagerDialog();
		break;
	case ID_CUT:
	case ID_EDIT_CUT:
		if (mode == BlocksetEditorCtrl::Mode::BOX_SELECT)
		{
			m_editor->HandleKeyDown('X', wxMOD_CONTROL);
		}
		else if (m_editor->GetMode() == BlocksetEditorCtrl::Mode::BLOCK_SELECT && m_editor->IsBlockSelectionValid())
		{
			m_blockclipboard = m_editor->GetSelectedBlock();
			m_editor->SetSelectedBlock(Landstalker::MapBlock());
		}
		else if (t != -1 && b != -1)
		{
			m_tileclipboard = m_editor->GetTile(b, t);
			m_editor->SetTile(b, t, Landstalker::Tile());
		}
		break;
	case ID_COPY:
	case ID_EDIT_COPY:
		if (mode == BlocksetEditorCtrl::Mode::BOX_SELECT)
		{
			m_editor->HandleKeyDown('C', wxMOD_CONTROL);
		}
		else if (m_editor->GetMode() == BlocksetEditorCtrl::Mode::BLOCK_SELECT && m_editor->IsBlockSelectionValid())
		{
			m_blockclipboard = m_editor->GetSelectedBlock();
		}
		else if (t != -1 && b != -1)
		{
			m_tileclipboard = m_editor->GetTile(b, t);
		}
		break;
	case ID_PASTE:
	case ID_EDIT_PASTE:
		if (mode == BlocksetEditorCtrl::Mode::BOX_SELECT)
		{
			m_editor->HandleKeyDown('V', wxMOD_CONTROL);
		}
		else if (m_editor->GetMode() == BlocksetEditorCtrl::Mode::BLOCK_SELECT && m_editor->IsBlockSelectionValid() && m_blockclipboard.has_value())
		{
			m_editor->SetSelectedBlock(*m_blockclipboard);
		}
		else if (t != -1 && b != -1 && m_tileclipboard.has_value())
		{
			m_editor->SetTile(b, t, *m_tileclipboard);
		}
		break;
	case ID_SWAP:
	case ID_EDIT_SWAP:
		if (m_editor->GetMode() == BlocksetEditorCtrl::Mode::BLOCK_SELECT && m_editor->IsBlockSelectionValid())
		{
			if (m_tileswap != -1 || !m_editor->IsBlockIndexValid(m_blockswap))
			{
				m_blockswap = m_editor->GetBlockSelection();
				m_tileswap = -1;
			}
			else
			{
				// Both halves of the swap belong to a single undo entry.
				m_editor->BeginUndoGroup();
				auto temp = m_editor->GetBlock(m_blockswap);
				m_editor->SetBlock(m_blockswap, m_editor->GetSelectedBlock());
				m_editor->SetSelectedBlock(temp);
				m_editor->EndUndoGroup();
				m_blockswap = -1;
				m_tileswap = -1;
			}
		}
		else if (t != -1 && b != -1)
		{
			if (m_tileswap == -1 || !m_editor->IsBlockIndexValid(m_blockswap))
			{
				m_blockswap = b;
				m_tileswap = t;
			}
			else
			{
				// Both halves of the swap belong to a single undo entry.
				m_editor->BeginUndoGroup();
				auto temp = m_editor->GetTile(m_blockswap, m_tileswap);
				m_editor->SetTile(m_blockswap, m_tileswap, m_editor->GetTile(b, t));
				m_editor->SetTile(b, t, temp);
				m_editor->EndUndoGroup();
				m_blockswap = -1;
				m_tileswap = -1;
			}
		}
		break;
	case ID_CLEAR:
	case ID_EDIT_CLEAR:
		if (mode == BlocksetEditorCtrl::Mode::BOX_SELECT)
		{
			m_editor->HandleKeyDown(WXK_DELETE, 0);
		}
		else if (m_editor->GetMode() == BlocksetEditorCtrl::Mode::BLOCK_SELECT && m_editor->IsBlockSelectionValid())
		{
			m_editor->SetSelectedBlock(Landstalker::MapBlock());
		}
		else if (t != -1 && b != -1)
		{
			m_editor->SetTile(b, t, Landstalker::Tile());
		}
		break;
	case ID_INSERT_BLOCK_BEFORE:
		if (!count)
		{
			if (m_editor->InsertBlock(0)) m_editor->SetBlockSelection(0);
		}
		else if (m_editor->IsBlockSelectionValid())
		{
			if (m_editor->InsertBlock(m_editor->GetBlockSelection()))
				m_editor->SetBlockSelection(m_editor->GetBlockSelection() + 1);
		}
		break;
	case ID_INSERT_BLOCK_AFTER:
		if (m_editor->IsBlockSelectionValid())
		{
			m_editor->InsertBlock(m_editor->GetBlockSelection() + 1);
		}
		break;
	case ID_DELETE_BLOCK:
		m_editor->DeleteBlock(m_editor->GetBlockSelection());
		break;
	// With a box selection active these act on the whole rectangle (same as Ctrl+H/E/P);
	// otherwise they toggle the single selected tile as before.
	case ID_HFLIP_TILE:
	{
		if (m_editor->HasBoxSelection())
		{
			m_editor->ToggleBoxAttribute(Landstalker::TileAttributes::Attribute::ATTR_HFLIP);
		}
		else if (m_editor->IsTileIndexValid(t) && m_editor->IsBlockIndexValid(b))
		{
			m_editor->ToggleHFlip(b, t);
		}
		break;
	}
	case ID_VFLIP_TILE:
	{
		if (m_editor->HasBoxSelection())
		{
			m_editor->ToggleBoxAttribute(Landstalker::TileAttributes::Attribute::ATTR_VFLIP);
		}
		else if (m_editor->IsTileIndexValid(t) && m_editor->IsBlockIndexValid(b))
		{
			m_editor->ToggleVFlip(b, t);
		}
		break;
	}
	case ID_TOGGLE_TILE_PRIORITY:
	{
		if (m_editor->HasBoxSelection())
		{
			m_editor->ToggleBoxAttribute(Landstalker::TileAttributes::Attribute::ATTR_PRIORITY);
		}
		else if (m_editor->IsTileIndexValid(t) && m_editor->IsBlockIndexValid(b))
		{
			m_editor->TogglePriority(b, t);
		}
		break;
	}
	case ID_BLOCK_SELECT:
	case ID_TOOLS_BLOCK_SELECT:
		m_editor->SetMode(BlocksetEditorCtrl::Mode::BLOCK_SELECT);
		break;
	case ID_TILE_SELECT:
	case ID_TOOLS_TILE_SELECT:
		m_editor->SetMode(BlocksetEditorCtrl::Mode::TILE_SELECT);
		break;
	case ID_PENCIL:
	case ID_TOOLS_TILE_DRAW:
		m_editor->SetMode(BlocksetEditorCtrl::Mode::PENCIL);
		break;
	case ID_BOX_SELECT:
	case ID_TOOLS_BOX_SELECT:
		m_editor->SetMode(BlocksetEditorCtrl::Mode::BOX_SELECT);
		break;
	case ID_LINE:
	case ID_TOOLS_LINE:
		m_editor->SetMode(BlocksetEditorCtrl::Mode::LINE);
		break;
	case ID_RECT_FILLED:
	case ID_TOOLS_RECT_FILLED:
		m_editor->SetMode(BlocksetEditorCtrl::Mode::RECTANGLE_FILLED);
		break;
	case ID_RECT_OUTLINE:
	case ID_TOOLS_RECT_OUTLINE:
		m_editor->SetMode(BlocksetEditorCtrl::Mode::RECTANGLE_OUTLINE);
		break;
	case ID_CIRCLE_FILLED:
	case ID_TOOLS_CIRCLE_FILLED:
		m_editor->SetMode(BlocksetEditorCtrl::Mode::CIRCLE_FILLED);
		break;
	case ID_CIRCLE_OUTLINE:
	case ID_TOOLS_CIRCLE_OUTLINE:
		m_editor->SetMode(BlocksetEditorCtrl::Mode::CIRCLE_OUTLINE);
		break;
	case ID_FILL:
	case ID_TOOLS_FILL:
		m_editor->SetMode(BlocksetEditorCtrl::Mode::FILL);
		break;
	case ID_BLOCK_UP:
		if (m_editor->IsBlockSelectionValid())
		{
			m_editor->SetBlockSelection(std::clamp<int>(m_editor->GetBlockSelection() - m_editor->GetControlBlockWidth(), 0, m_editor->GetBlockmapSize() - 1));
		}
		else
		{
			m_editor->SetBlockSelection(0);
		}
		break;
	case ID_BLOCK_DOWN:
		if (m_editor->IsBlockSelectionValid())
		{
			m_editor->SetBlockSelection(std::clamp<int>(m_editor->GetBlockSelection() + m_editor->GetControlBlockWidth(), 0, m_editor->GetBlockmapSize() - 1));
		}
		else
		{
			m_editor->SetBlockSelection(0);
		}
		break;
	case ID_BLOCK_LEFT:
		if (m_editor->IsBlockSelectionValid())
		{
			m_editor->SetBlockSelection(std::clamp<int>(m_editor->GetBlockSelection() - 1, 0, m_editor->GetBlockmapSize() - 1));
		}
		else
		{
			m_editor->SetBlockSelection(0);
		}
		break;
	case ID_BLOCK_RIGHT:
		if (m_editor->IsBlockSelectionValid())
		{
			m_editor->SetBlockSelection(std::clamp<int>(m_editor->GetBlockSelection() + 1, 0, m_editor->GetBlockmapSize() - 1));
		}
		else
		{
			m_editor->SetBlockSelection(0);
		}
		break;
	case ID_TILE_UP:
	case ID_TILE_DOWN:
	case ID_TILE_LEFT:
	case ID_TILE_RIGHT:
	{
		const int cols = m_editor->GetControlBlockWidth();
		if (!count || cols <= 0) break;
		int x = 0, y = 0;
		if (b >= 0 && t >= 0)
		{
			x = 2 * (b % cols) + t % 2 + (id == ID_TILE_RIGHT) - (id == ID_TILE_LEFT);
			y = 2 * (b / cols) + t / 2 + (id == ID_TILE_DOWN) - (id == ID_TILE_UP);
		}
		if (x < 0 || x >= 2 * cols || y < 0) break;
		const int block = (y / 2) * cols + x / 2;
		if (!m_editor->IsBlockIndexValid(block)) break;
		const int tile = 2 * (y % 2) + x % 2;
		m_editor->SetTileHover(block, tile);
		m_editor->SetTileSelection(block, tile);
		break;
	}
	case ID_SELECT_TILE:
		if (m_editor->IsTileHoverValid())
		{
			if (!BlocksetEditorCtrl::IsDrawMode(m_editor->GetMode()))
			{
				m_editor->SetMode(BlocksetEditorCtrl::Mode::PENCIL);
			}
			m_editor->SetDrawTile(m_editor->GetHoveredTile());
			m_tileset->SelectTile(m_editor->GetHoveredTile().GetIndex());
		}
		break;
	case ID_DRAW_TILE:
		if (m_editor->IsTileHoverValid())
		{
			if (!BlocksetEditorCtrl::IsDrawMode(m_editor->GetMode()))
			{
				m_editor->SetMode(BlocksetEditorCtrl::Mode::PENCIL);
			}
			m_editor->SetHoveredTile(m_editor->GetDrawTile());
		}
		break;
	case ID_CLEAR_SELECTION:
		m_editor->SetBlockSelection(-1);
		m_editor->SetTileHover(-1, -1);
		m_editor->SetTileSelection(-1, -1);
		break;
	default:
		break;
	}
	if (count != m_editor->GetBlockmapSize() || mode != m_editor->GetMode() ||
	    id == ID_EDIT_UNDO || id == ID_EDIT_REDO || id == ID_CLEAR_SELECTION)
		m_tileswap = m_blockswap = -1;
	if (count != m_editor->GetBlockmapSize()) FireEvent(EVT_PROPERTIES_UPDATE);
	UpdateUI();
	FireEvent(EVT_STATUSBAR_UPDATE);
}

void BlocksetEditorFrame::UpdateUI() const
{
	CheckMenuItem(ID_TOOLS_TILES, IsPaneVisible(m_tileset));
	CheckMenuItem(ID_TOOLS_TOOLBAR, IsToolbarVisible("Blockset"));
	CheckMenuItem(ID_TOOLS_TOOLS_TOOLBAR, IsToolbarVisible("Tools"));
	if (m_editor != nullptr)
	{
		EnableMenuItem(ID_EDIT_UNDO, m_editor->CanUndo());
		EnableMenuItem(ID_EDIT_REDO, m_editor->CanRedo());
		EnableToolbarItem("Blockset", ID_EDIT_UNDO, m_editor->CanUndo());
		EnableToolbarItem("Blockset", ID_EDIT_REDO, m_editor->CanRedo());
		// Mode buttons live on the Tools toolbar as check items, with exclusivity here.
		const auto mode = m_editor->GetMode();
		CheckToolbarItem("Tools", ID_BLOCK_SELECT, mode == BlocksetEditorCtrl::Mode::BLOCK_SELECT);
		CheckToolbarItem("Tools", ID_TILE_SELECT, mode == BlocksetEditorCtrl::Mode::TILE_SELECT);
		CheckToolbarItem("Tools", ID_PENCIL, mode == BlocksetEditorCtrl::Mode::PENCIL);
		CheckToolbarItem("Tools", ID_BOX_SELECT, mode == BlocksetEditorCtrl::Mode::BOX_SELECT);
		CheckToolbarItem("Tools", ID_LINE, mode == BlocksetEditorCtrl::Mode::LINE);
		CheckToolbarItem("Tools", ID_RECT_FILLED, mode == BlocksetEditorCtrl::Mode::RECTANGLE_FILLED);
		CheckToolbarItem("Tools", ID_RECT_OUTLINE, mode == BlocksetEditorCtrl::Mode::RECTANGLE_OUTLINE);
		CheckToolbarItem("Tools", ID_CIRCLE_FILLED, mode == BlocksetEditorCtrl::Mode::CIRCLE_FILLED);
		CheckToolbarItem("Tools", ID_CIRCLE_OUTLINE, mode == BlocksetEditorCtrl::Mode::CIRCLE_OUTLINE);
		CheckToolbarItem("Tools", ID_FILL, mode == BlocksetEditorCtrl::Mode::FILL);
		CheckMenuItem(ID_VIEW_TOGGLE_ALPHA, !m_editor->GetAlphaEnabled());
		CheckToolbarItem("Blockset", ID_TOGGLE_ALPHA, !m_editor->GetAlphaEnabled());
		CheckMenuItem(ID_VIEW_TOGGLE_GRIDLINES, m_editor->GetBordersEnabled());
		CheckToolbarItem("Blockset", ID_TOGGLE_GRIDLINES, m_editor->GetBordersEnabled());
		CheckMenuItem(ID_VIEW_TOGGLE_TILE_NOS, m_editor->GetTileNumbersEnabled());
		CheckToolbarItem("Blockset", ID_TOGGLE_TILE_NUMBERS, m_editor->GetTileNumbersEnabled());
		switch (m_editor->GetMode())
		{
		case BlocksetEditorCtrl::Mode::BLOCK_SELECT:
			CheckMenuItem(ID_TOOLS_BLOCK_SELECT, true);
			EnableToolbarItem("Blockset", ID_DELETE_BLOCK, m_editor->GetBlockmapSize() > 1 && m_editor->IsBlockSelectionValid());
			EnableToolbarItem("Blockset", ID_INSERT_BLOCK_BEFORE, m_blocks && (!m_editor->GetBlockmapSize() || m_editor->IsBlockSelectionValid()));
			EnableToolbarItem("Blockset", ID_INSERT_BLOCK_AFTER, m_editor->IsBlockSelectionValid());
			EnableToolbarItem("Blockset", ID_VFLIP_TILE, false);
			EnableToolbarItem("Blockset", ID_HFLIP_TILE, false);
			EnableToolbarItem("Blockset", ID_TOGGLE_TILE_PRIORITY, false);
			EnableToolbarItem("Blockset", ID_CUT, m_editor->IsBlockSelectionValid());
			EnableToolbarItem("Blockset", ID_COPY, m_editor->IsBlockSelectionValid());
			EnableToolbarItem("Blockset", ID_PASTE, m_editor->IsBlockSelectionValid() && m_blockclipboard.has_value());
			EnableToolbarItem("Blockset", ID_SWAP, m_editor->IsBlockSelectionValid());
			EnableToolbarItem("Blockset", ID_CLEAR, m_editor->IsBlockSelectionValid());
			EnableMenuItem(ID_EDIT_CUT, m_editor->IsBlockSelectionValid());
			EnableMenuItem(ID_EDIT_COPY, m_editor->IsBlockSelectionValid());
			EnableMenuItem(ID_EDIT_PASTE, m_editor->IsBlockSelectionValid() && m_blockclipboard.has_value());
			EnableMenuItem(ID_EDIT_SWAP, m_editor->IsBlockSelectionValid());
			EnableMenuItem(ID_EDIT_CLEAR, m_editor->IsBlockSelectionValid());
			break;
		case BlocksetEditorCtrl::Mode::TILE_SELECT:
			CheckMenuItem(ID_TOOLS_TILE_SELECT, true);
			EnableToolbarItem("Blockset", ID_DELETE_BLOCK, false);
			EnableToolbarItem("Blockset", ID_INSERT_BLOCK_BEFORE, false);
			EnableToolbarItem("Blockset", ID_INSERT_BLOCK_AFTER, false);
			EnableToolbarItem("Blockset", ID_VFLIP_TILE, m_editor->IsTileSelectionValid());
			EnableToolbarItem("Blockset", ID_HFLIP_TILE, m_editor->IsTileSelectionValid());
			EnableToolbarItem("Blockset", ID_TOGGLE_TILE_PRIORITY, m_editor->IsTileSelectionValid());
			EnableToolbarItem("Blockset", ID_CUT, m_editor->IsTileSelectionValid());
			EnableToolbarItem("Blockset", ID_COPY, m_editor->IsTileSelectionValid());
			EnableToolbarItem("Blockset", ID_PASTE, m_editor->IsTileSelectionValid() && m_tileclipboard.has_value());
			EnableToolbarItem("Blockset", ID_SWAP, m_editor->IsTileSelectionValid());
			EnableToolbarItem("Blockset", ID_CLEAR, m_editor->IsTileSelectionValid());
			EnableMenuItem(ID_EDIT_CUT, m_editor->IsTileSelectionValid());
			EnableMenuItem(ID_EDIT_COPY, m_editor->IsTileSelectionValid());
			EnableMenuItem(ID_EDIT_PASTE, m_editor->IsTileSelectionValid() && m_tileclipboard.has_value());
			EnableMenuItem(ID_EDIT_SWAP, m_editor->IsTileSelectionValid());
			EnableMenuItem(ID_EDIT_CLEAR, m_editor->IsTileSelectionValid());
			break;
		case BlocksetEditorCtrl::Mode::PENCIL:
		case BlocksetEditorCtrl::Mode::LINE:
		case BlocksetEditorCtrl::Mode::RECTANGLE_FILLED:
		case BlocksetEditorCtrl::Mode::RECTANGLE_OUTLINE:
		case BlocksetEditorCtrl::Mode::CIRCLE_FILLED:
		case BlocksetEditorCtrl::Mode::CIRCLE_OUTLINE:
		case BlocksetEditorCtrl::Mode::FILL:
			// All the draw modes share the pencil's hover-based enablement.
			switch (mode)
			{
			case BlocksetEditorCtrl::Mode::LINE:
				CheckMenuItem(ID_TOOLS_LINE, true);
				break;
			case BlocksetEditorCtrl::Mode::RECTANGLE_FILLED:
				CheckMenuItem(ID_TOOLS_RECT_FILLED, true);
				break;
			case BlocksetEditorCtrl::Mode::RECTANGLE_OUTLINE:
				CheckMenuItem(ID_TOOLS_RECT_OUTLINE, true);
				break;
			case BlocksetEditorCtrl::Mode::CIRCLE_FILLED:
				CheckMenuItem(ID_TOOLS_CIRCLE_FILLED, true);
				break;
			case BlocksetEditorCtrl::Mode::CIRCLE_OUTLINE:
				CheckMenuItem(ID_TOOLS_CIRCLE_OUTLINE, true);
				break;
			case BlocksetEditorCtrl::Mode::FILL:
				CheckMenuItem(ID_TOOLS_FILL, true);
				break;
			default:
				CheckMenuItem(ID_TOOLS_TILE_DRAW, true);
				break;
			}
			EnableToolbarItem("Blockset", ID_DELETE_BLOCK, false);
			EnableToolbarItem("Blockset", ID_INSERT_BLOCK_BEFORE, false);
			EnableToolbarItem("Blockset", ID_INSERT_BLOCK_AFTER, false);
			EnableToolbarItem("Blockset", ID_VFLIP_TILE, m_blocks != nullptr);
			EnableToolbarItem("Blockset", ID_HFLIP_TILE, m_blocks != nullptr);
			EnableToolbarItem("Blockset", ID_TOGGLE_TILE_PRIORITY, m_blocks != nullptr);
			EnableToolbarItem("Blockset", ID_CUT, m_editor->IsTileHoverValid());
			EnableToolbarItem("Blockset", ID_COPY, m_editor->IsTileHoverValid());
			EnableToolbarItem("Blockset", ID_PASTE, m_editor->IsTileHoverValid() && m_tileclipboard.has_value());
			EnableToolbarItem("Blockset", ID_SWAP, m_editor->IsTileHoverValid());
			EnableToolbarItem("Blockset", ID_CLEAR, m_editor->IsTileHoverValid());
			EnableMenuItem(ID_EDIT_CUT, m_editor->IsTileHoverValid());
			EnableMenuItem(ID_EDIT_COPY, m_editor->IsTileHoverValid());
			EnableMenuItem(ID_EDIT_PASTE, m_editor->IsTileHoverValid() && m_tileclipboard.has_value());
			EnableMenuItem(ID_EDIT_SWAP, m_editor->IsTileHoverValid());
			EnableMenuItem(ID_EDIT_CLEAR, m_editor->IsTileHoverValid());
			break;
		case BlocksetEditorCtrl::Mode::BOX_SELECT:
			CheckMenuItem(ID_TOOLS_BOX_SELECT, true);
			EnableToolbarItem("Blockset", ID_DELETE_BLOCK, false);
			EnableToolbarItem("Blockset", ID_INSERT_BLOCK_BEFORE, false);
			EnableToolbarItem("Blockset", ID_INSERT_BLOCK_AFTER, false);
			// The flip/priority buttons act on the whole box selection here.
			EnableToolbarItem("Blockset", ID_VFLIP_TILE, m_editor->HasBoxSelection());
			EnableToolbarItem("Blockset", ID_HFLIP_TILE, m_editor->HasBoxSelection());
			EnableToolbarItem("Blockset", ID_TOGGLE_TILE_PRIORITY, m_editor->HasBoxSelection());
			// Cut/copy/paste run through the box selection's own keyboard handling.
			EnableToolbarItem("Blockset", ID_CUT, m_editor->HasBoxSelection());
			EnableToolbarItem("Blockset", ID_COPY, m_editor->HasBoxSelection());
			EnableToolbarItem("Blockset", ID_PASTE, m_editor->CanPasteBox());
			EnableToolbarItem("Blockset", ID_SWAP, false);
			EnableToolbarItem("Blockset", ID_CLEAR, m_editor->HasBoxSelection());
			EnableMenuItem(ID_EDIT_CUT, m_editor->HasBoxSelection());
			EnableMenuItem(ID_EDIT_COPY, m_editor->HasBoxSelection());
			EnableMenuItem(ID_EDIT_PASTE, m_editor->CanPasteBox());
			EnableMenuItem(ID_EDIT_SWAP, false);
			EnableMenuItem(ID_EDIT_CLEAR, m_editor->HasBoxSelection());
			break;
		}
		if (m_palette_select && m_palette_select->GetStringSelection() != m_editor->GetActivePalette())
		{
			m_palette_select->SetStringSelection(m_editor->GetActivePalette());
		}
		if (m_zoomslider && m_zoomslider->GetValue() != m_editor->GetPixelSize())
		{
			m_zoomslider->SetValue(m_editor->GetPixelSize());
		}
	}
}

void BlocksetEditorFrame::InitStatusBar(wxStatusBar& status) const
{
	status.SetFieldsCount(3);
	status.SetStatusText("", 0);
	status.SetStatusText("", 1);
	status.SetStatusText("", 2);
}

void BlocksetEditorFrame::UpdateStatusBar(wxStatusBar& status, wxCommandEvent& /*evt*/) const
{
	std::ostringstream ss;
	if (m_editor->IsBlockSelectionValid())
	{
		ss << "Block: " << m_editor->GetBlockSelection();
		if (m_editor->IsTileSelectionValid() &&
		    (m_editor->GetMode() != BlocksetEditorCtrl::Mode::BLOCK_SELECT))
		{
			ss << ", Tile: " << m_editor->GetTileSelection();
		}
	}
	if (m_editor->IsBlockHoverValid())
	{
		if (ss.tellp() > 0)
		{
			ss << " ";
		}
		ss << "(Cursor at block " << m_editor->GetBlockHover();
		if (m_editor->IsTileHoverValid() &&
		    (m_editor->GetMode() != BlocksetEditorCtrl::Mode::BLOCK_SELECT))
		{
			ss << ", tile " << m_editor->GetTileHover();
		}
		ss << ")";
	}
	status.SetStatusText(ss.str(), 0);
	ss.str(std::string());
	switch (m_editor->GetMode())
	{
	case BlocksetEditorCtrl::Mode::BLOCK_SELECT:
		ss << "BLOCK SELECT";
		break;
	case BlocksetEditorCtrl::Mode::TILE_SELECT:
		ss << "TILE SELECT";
		break;
	case BlocksetEditorCtrl::Mode::PENCIL:
		ss << "DRAW";
		break;
	case BlocksetEditorCtrl::Mode::BOX_SELECT:
		ss << "BOX SELECT";
		break;
	case BlocksetEditorCtrl::Mode::LINE:
		ss << "DRAW LINE";
		break;
	case BlocksetEditorCtrl::Mode::RECTANGLE_FILLED:
		ss << "DRAW FILLED RECTANGLE";
		break;
	case BlocksetEditorCtrl::Mode::RECTANGLE_OUTLINE:
		ss << "DRAW RECTANGLE";
		break;
	case BlocksetEditorCtrl::Mode::CIRCLE_FILLED:
		ss << "DRAW FILLED CIRCLE";
		break;
	case BlocksetEditorCtrl::Mode::CIRCLE_OUTLINE:
		ss << "DRAW CIRCLE";
		break;
	case BlocksetEditorCtrl::Mode::FILL:
		ss << "FILL";
		break;
	default:
		break;
	}
	if (BlocksetEditorCtrl::IsDrawMode(m_editor->GetMode()))
	{
		const auto tile = m_editor->GetDrawTile();
		using Attribute = Landstalker::TileAttributes::Attribute;
		ss << " - Tile " << tile.GetIndex();
		if (tile.Attributes().getAttribute(Attribute::ATTR_HFLIP)) ss << " H";
		if (tile.Attributes().getAttribute(Attribute::ATTR_VFLIP)) ss << " V";
		if (tile.Attributes().getAttribute(Attribute::ATTR_PRIORITY)) ss << " P";
	}
	status.SetStatusText(ss.str(), 1);
	status.SetStatusText(wxString::Format("Zoom: %d", m_editor->GetPixelSize()), 2);
}

void BlocksetEditorFrame::ShowBlocksetManagerDialog()
{
	if (!m_gd)
	{
		return;
	}
	// Open on the blockset being edited, so the dialog lands on what is in front of you.
	const std::string select = m_blocks ? m_blocks->GetName() : std::string();

	BlocksetManagerDialog dlg(this, m_gd, select);
	dlg.ShowModal();
	const auto to_open = dlg.GetBlocksetToOpen();
	if (!dlg.HasChanges() && to_open.empty())
	{
		return;
	}

	// A rename or delete can leave the open blockset's name meaningless, so fall back to
	// whatever the dialog left selected, then to the first blockset there is.
	const auto room_data = m_gd->GetRoomData();
	std::string target = to_open.empty() ? select : to_open;
	if (target.empty() || room_data->GetAllBlocksets().count(target) == 0)
	{
		const auto all = room_data->GetAllBlocksets();
		target = all.empty() ? std::string() : all.cbegin()->first;
	}

	std::wstring path;
	if (!target.empty())
	{
		const auto entry = room_data->GetBlockset(target);
		const auto tileset = entry ? room_data->GetTileset(entry->GetTileset()) : nullptr;
		if (tileset)
		{
			// Blocksets are nested under the tileset they belong to.
			const auto tileset_name = tileset->GetName();
			path = L"Blocksets/" + std::wstring(tileset_name.cbegin(), tileset_name.cend()) +
				L"/" + std::wstring(target.cbegin(), target.cend());
		}
	}

	if (!dlg.HasChanges())
	{
		// Nothing moved, so the tree is still correct - just follow the double-click.
		wxCommandEvent evt(EVT_GO_TO_NAV_ITEM);
		evt.SetString(wxString(path));
		evt.SetClientData(this);
		wxPostEvent(this, evt);
		return;
	}

	// Adding, deleting, renaming or moving a blockset changes the entries under Blocksets,
	// which the editor cannot patch one at a time, so the tree is rebuilt from the game
	// data. That closes this editor, hence naming what to reopen.
	wxCommandEvent evt(EVT_REBUILD_NAV_TREE);
	evt.SetInt(-1);
	evt.SetString(wxString(path));
	evt.SetClientData(this);
	wxPostEvent(this, evt);
}

void BlocksetEditorFrame::OnExportBin()
{
	const wxString default_file = m_blocks->GetName() + ".cbs";
	wxFileDialog fd(this, _("Export Blockset As Binary"), "", default_file, "Compressed Blockset file (*.cbs)|*.cbs|All Files (*.*)|*.*", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
	if (fd.ShowModal() == wxID_OK)
	{
		ExportBin(fd.GetPath().ToStdString());
	}
}

void BlocksetEditorFrame::OnExportPng()
{
	const wxString default_file = m_blocks->GetName() + ".png";
	wxFileDialog fd(this, _("Export Blockset As PNG"), "", default_file, "PNG Image (*.png)|*.png|All Files (*.*)|*.*", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
	if (fd.ShowModal() == wxID_OK)
	{
		ExportPng(fd.GetPath().ToStdString());
	}
}

void BlocksetEditorFrame::OnExportCsv()
{
	const wxString default_file = m_blocks->GetName() + ".csv";
	wxFileDialog fd(this, _("Export Blockset As CSV"), "", default_file, "Comma-Separated Values file (*.csv)|*.csv|All Files (*.*)|*.*", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
	if (fd.ShowModal() == wxID_OK)
	{
		ExportCsv(fd.GetPath().ToStdString());
	}
}

void BlocksetEditorFrame::OnImportBin()
{
	wxFileDialog fd(this, _("Import Blockset From CBS"), "", "", "Compressed Blockset file (*.cbs)|*.cbs|All Files (*.*)|*.*",
		wxFD_OPEN | wxFD_FILE_MUST_EXIST);
	if (fd.ShowModal() == wxID_OK)
	{
		std::string path = fd.GetPath().ToStdString();
		ImportBin(path);
	}
}

void BlocksetEditorFrame::OnImportCsv()
{
	wxFileDialog fd(this, _("Import Blockset From CSV"), "", "", "Comma-Separated Values file (*.csv)|*.csv|All Files (*.*)|*.*",
		wxFD_OPEN | wxFD_FILE_MUST_EXIST);
	if (fd.ShowModal() == wxID_OK)
	{
		std::string path = fd.GetPath().ToStdString();
		ImportCsv(path);
	}
}
