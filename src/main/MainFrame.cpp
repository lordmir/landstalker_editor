#include <main/MainFrame.h>
#include <main/AssemblyAssets.h>
#include <landstalker/main/AssetExport.h>
#include <landstalker/main/AssetImport.h>
#include <wx/wfstream.h>
#include <wx/zipstrm.h>
#include <zlib.h>
#include <wx/stopwatch.h>

#include <fstream>
#include <sstream>
#include <cstring>
#include <iomanip>
#include <set>
#include <codecvt>
#include <locale>
#include <algorithm>
#include <filesystem>
#include <future>

#include <wx/wx.h>
#include <wx/wupdlock.h>
#include <wx/filename.h>
#include <wx/aboutdlg.h>
#include <wx/dcclient.h>
#include <wx/msgdlg.h>
#include <wx/richmsgdlg.h>
#include <wx/artprov.h>
#include <wx/hyperlink.h>
#include <wx/statbmp.h>
#include <wx/colour.h>
#include <wx/graphics.h>
#include <wx/progdlg.h>

#include <landstalker/main/Rom.h>
#include <landstalker/misc/Utils.h>
#include <landstalker/2d_maps/Blockmap2D.h>
#include <main/ImageBufferWx.h>
#include <misc/AssemblyBuilderDialog.h>
#include <misc/ApplicationPreferencesDialog.h>
#include <misc/PreferencesDialog.h>
#include <rooms/BlocksetManagerDialog.h>
#include <rooms/RoomManagerDialog.h>
#include <rooms/TilesetManagerDialog.h>
#include <sprites/SpriteManagerDialog.h>

MainFrame::MainFrame(wxWindow* parent, const std::string& filename)
    : MainFrameBaseClass(parent),
      m_mode(Mode::NONE),
	  m_activeEditor(nullptr),
      m_g(nullptr)
{
    Freeze();
    m_mnu_save_assets = m_mnu_file->Insert(3, wxID_ANY, _("Save Assets &ZIP..."),
        _("Export the current project as a Landstalker engine assets archive"));
    Bind(wxEVT_MENU, &MainFrame::OnSaveAssets, this, m_mnu_save_assets->GetId());
    m_imgs = new ImageList();
    m_imgs32 = new ImageList(true);
    wxGridSizer* sizer = new wxGridSizer(1);
    m_editors.insert({ EditorType::TILESET, new TilesetEditorFrame(this->m_mainwin, m_imgs) });
    m_editors.insert({ EditorType::STRING, new StringEditorFrame(this->m_mainwin, m_imgs) });
    m_editors.insert({ EditorType::PALETTE, new PaletteListFrame(this->m_mainwin, m_imgs) });
    m_editors.insert({ EditorType::MAP_VIEW, new RoomViewerFrame(this->m_mainwin, m_imgs) });
    m_editors.insert({ EditorType::MAP_2D, new Map2DEditorFrame(this->m_mainwin, m_imgs) });
    m_editors.insert({ EditorType::BLOCKSET, new BlocksetEditorFrame(this->m_mainwin, m_imgs) });
    m_editors.insert({ EditorType::SPRITE, new SpriteEditorFrame(this->m_mainwin, m_imgs) });
    m_editors.insert({ EditorType::ENTITY, new EntityViewerFrame(this->m_mainwin, m_imgs) });
    m_editors.insert({ EditorType::BEHAVIOUR_SCRIPT, new BehaviourScriptEditorFrame(this->m_mainwin, m_imgs) });
    m_editors.insert({ EditorType::SCRIPT, new ScriptEditorFrame(this->m_mainwin, m_imgs) });
    m_editors.insert({ EditorType::SCRIPT_TABLE, new ScriptTableTreeEditorFrame(this->m_mainwin, m_imgs) });
    m_editors.insert({ EditorType::PROGRESS_FLAGS, new ProgressFlagsEditorFrame(this->m_mainwin, m_imgs) });
    m_editors.insert({ EditorType::CHARACTER_SFX, new CharacterSfxEditorFrame(this->m_mainwin, m_imgs) });
    m_editors.insert({ EditorType::ROOM_CONSTANTS, new RoomConstantsEditorFrame(this->m_mainwin, m_imgs) });
    m_editors.insert({ EditorType::INVENTORY_LAYOUT, new InventoryLayoutFrame(this->m_mainwin, m_imgs) });
    m_editors.insert({ EditorType::EQUIP_LAYOUT, new EquipLayoutFrame(this->m_mainwin, m_imgs) });
    m_editors.insert({ EditorType::INPUT_TABLE, new InputTableFrame(this->m_mainwin, m_imgs) });
    m_editors.insert({ EditorType::FRIDAY_ANIMATION, new FridayAnimationFrame(this->m_mainwin, m_imgs) });
    m_editors.insert({ EditorType::DAMAGE_CONSTANTS, new DamageConstantsFrame(this->m_mainwin, m_imgs) });
    m_editors.insert({ EditorType::CUTSCENE_ACTIONS, new CutsceneEditorFrame(this->m_mainwin, m_imgs) });
    m_editors.insert({ EditorType::TRIGGER_ACTIONS, new TriggerEditorFrame(this->m_mainwin, m_imgs) });
    m_editors.insert({ EditorType::ROOM_ACTIONS, new RoomActionsEditorFrame(this->m_mainwin, m_imgs) });
    m_editors.insert({ EditorType::ITEM_USE, new ItemUseEditorFrame(this->m_mainwin, m_imgs) });
    m_editors.insert({ EditorType::CHARSET, new CharsetEditorFrame(this->m_mainwin, m_imgs) });
    m_editors.insert({ EditorType::AUDIO_SAMPLES, new SampleEditorFrame(this->m_mainwin, m_imgs) });
    m_editors.insert({ EditorType::AUDIO_SEQUENCE, new AudioSequenceEditorFrame(this->m_mainwin, m_imgs) });
    m_editors.insert({ EditorType::AUDIO_BANK_MAPPING, new AudioBankMappingFrame(this->m_mainwin, m_imgs) });
    m_editors.insert({ EditorType::YM_INSTRUMENTS, new YmInstrumentEditorFrame(this->m_mainwin, m_imgs) });
    m_editors.insert({ EditorType::INSTRUMENT_PARAMS, new InstrumentParamsFrame(this->m_mainwin, m_imgs) });
#ifdef __WXGTK__
    // GTK panels show the host background behind native labels and group boxes.
    m_mainwin->SetBackgroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_BTNFACE));
#else
    m_mainwin->SetBackgroundColour(*wxBLACK);
#endif
    for (const auto& editor : m_editors)
    {
        sizer->Add(editor.second, 1, wxEXPAND | wxALL);
        sizer->Hide(editor.second);
    }
    this->m_mainwin->SetSizer(sizer);
    sizer->Layout();

    // Back/forward buttons above the browser tree, for stepping through visited items.
    if (m_panel_browser && m_panel_browser->GetSizer())
    {
        wxBoxSizer* navbar = new wxBoxSizer(wxHORIZONTAL);
        m_nav_back = new wxBitmapButton(m_panel_browser, wxID_ANY,
            wxArtProvider::GetBitmap(wxART_GO_BACK, wxART_BUTTON));
        m_nav_fwd = new wxBitmapButton(m_panel_browser, wxID_ANY,
            wxArtProvider::GetBitmap(wxART_GO_FORWARD, wxART_BUTTON));
        m_nav_back->SetToolTip("Back");
        m_nav_fwd->SetToolTip("Forward");
        m_nav_back->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { NavigateHistory(m_nav_pos - 1); });
        m_nav_fwd->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { NavigateHistory(m_nav_pos + 1); });
        navbar->Add(m_nav_back, 0, wxRIGHT, 2);
        navbar->Add(m_nav_fwd, 0);
        // Quick asset buttons: add to / delete from the highlighted category, and open its
        // manager dialog. They light up for the categories a manager dialog exists for.
        m_asset_add = new wxBitmapButton(m_panel_browser, wxID_ANY,
            wxArtProvider::GetBitmap(wxART_PLUS, wxART_BUTTON));
        m_asset_remove = new wxBitmapButton(m_panel_browser, wxID_ANY,
            wxArtProvider::GetBitmap(wxART_MINUS, wxART_BUTTON));
        m_asset_manager = new wxBitmapButton(m_panel_browser, wxID_ANY,
            wxArtProvider::GetBitmap(wxART_LIST_VIEW, wxART_BUTTON));
        m_asset_add->SetToolTip("Add a new item to the highlighted category");
        m_asset_remove->SetToolTip("Delete the highlighted item");
        m_asset_manager->SetToolTip("Open the manager for the highlighted category");
        m_asset_add->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { ShowAssetManagerForSelection(AssetAction::ADD); });
        m_asset_remove->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { ShowAssetManagerForSelection(AssetAction::REMOVE); });
        m_asset_manager->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { ShowAssetManagerForSelection(AssetAction::OPEN); });
        navbar->AddSpacer(8);
        navbar->Add(m_asset_add, 0, wxRIGHT, 2);
        navbar->Add(m_asset_remove, 0, wxRIGHT, 2);
        navbar->Add(m_asset_manager, 0);
        m_panel_browser->GetSizer()->Insert(0, navbar, 0, wxLEFT | wxTOP | wxBOTTOM, 4);
        m_panel_browser->Layout();
        m_browser->Bind(wxEVT_TREE_SEL_CHANGED, &MainFrame::OnBrowserSelectionChanged, this);
        UpdateNavButtons();
        UpdateAssetButtons();
    }

    SetMode(Mode::NONE);
    m_mnu_save_as_asm->Enable(false);
    m_mnu_save_assets->Enable(false);
    m_mnu_save_to_rom->Enable(false);
    m_mnu_save->Enable(false);
    m_mnu_build_asm->Enable(false);
    m_mnu_run_emu->Enable(false);
    Thaw();
    InitConfig();
    if (!filename.empty())
    {
        OpenFile(filename.c_str());
    }
	this->Connect(EVT_STATUSBAR_INIT, wxCommandEventHandler(MainFrame::OnStatusBarInit), nullptr, this);
	this->Connect(EVT_STATUSBAR_UPDATE, wxCommandEventHandler(MainFrame::OnStatusBarUpdate), nullptr, this);
	this->Connect(EVT_STATUSBAR_CLEAR, wxCommandEventHandler(MainFrame::OnStatusBarClear), nullptr, this);
	this->m_statusbar->Connect(wxEVT_LEFT_DOWN, wxMouseEventHandler(MainFrame::OnStatusBarClick), nullptr, this);
	this->Connect(EVT_PROPERTIES_INIT, wxCommandEventHandler(MainFrame::OnPropertiesInit), nullptr, this);
	this->Connect(EVT_PROPERTIES_UPDATE, wxCommandEventHandler(MainFrame::OnPropertiesUpdate), nullptr, this);
	this->Connect(EVT_PROPERTIES_CLEAR, wxCommandEventHandler(MainFrame::OnPropertiesClear), nullptr, this);
	this->Connect(wxEVT_PG_CHANGED, wxPropertyGridEventHandler(MainFrame::OnPropertyChange), nullptr, this);
	this->Connect(EVT_MENU_INIT, wxCommandEventHandler(MainFrame::OnMenuInit), nullptr, this);
	this->Connect(EVT_MENU_CLEAR, wxCommandEventHandler(MainFrame::OnMenuClear), nullptr, this);
	this->Connect(wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler(MainFrame::OnMenuClick), nullptr, this);
    this->Connect(wxEVT_AUI_PANE_CLOSE, wxAuiManagerEventHandler(MainFrame::OnPaneClose), nullptr, this);
    this->Connect(EVT_GO_TO_NAV_ITEM, wxCommandEventHandler(MainFrame::OnGoToNavItem), nullptr, this);
    this->Connect(EVT_RECORD_NAV_LOCATION, wxCommandEventHandler(MainFrame::OnRecordNavLocation), nullptr, this);
    this->Connect(EVT_RENAME_NAV_ITEM, wxCommandEventHandler(MainFrame::OnRenameNavItem), nullptr, this);
    this->Connect(EVT_DELETE_NAV_ITEM, wxCommandEventHandler(MainFrame::OnDeleteNavItem), nullptr, this);
    this->Connect(EVT_ADD_NAV_ITEM, wxCommandEventHandler(MainFrame::OnAddNavItem), nullptr, this);
    this->Connect(EVT_REBUILD_NAV_TREE, wxCommandEventHandler(MainFrame::OnRebuildNavTree), nullptr, this);
}

MainFrame::~MainFrame()
{
    // The browser can send a final selection change after the asset buttons are gone.
    m_browser->Unbind(wxEVT_TREE_SEL_CHANGED, &MainFrame::OnBrowserSelectionChanged, this);
    this->Disconnect(EVT_STATUSBAR_INIT, wxCommandEventHandler(MainFrame::OnStatusBarInit), nullptr, this);
    this->Disconnect(EVT_STATUSBAR_UPDATE, wxCommandEventHandler(MainFrame::OnStatusBarUpdate), nullptr, this);
    this->Disconnect(EVT_STATUSBAR_CLEAR, wxCommandEventHandler(MainFrame::OnStatusBarClear), nullptr, this);
    this->m_statusbar->Disconnect(wxEVT_LEFT_DOWN, wxMouseEventHandler(MainFrame::OnStatusBarClick), nullptr, this);
    this->Disconnect(EVT_PROPERTIES_INIT, wxCommandEventHandler(MainFrame::OnPropertiesInit), nullptr, this);
    this->Disconnect(EVT_PROPERTIES_UPDATE, wxCommandEventHandler(MainFrame::OnPropertiesUpdate), nullptr, this);
    this->Disconnect(EVT_PROPERTIES_CLEAR, wxCommandEventHandler(MainFrame::OnPropertiesClear), nullptr, this);
    this->Disconnect(wxEVT_PG_CHANGED, wxPropertyGridEventHandler(MainFrame::OnPropertyChange), nullptr, this);
    this->Disconnect(EVT_MENU_INIT, wxCommandEventHandler(MainFrame::OnMenuInit), nullptr, this);
    this->Disconnect(EVT_MENU_CLEAR, wxCommandEventHandler(MainFrame::OnMenuClear), nullptr, this);
    this->Disconnect(wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler(MainFrame::OnMenuClick), nullptr, this);
    this->Disconnect(wxEVT_AUI_PANE_CLOSE, wxAuiManagerEventHandler(MainFrame::OnPaneClose), nullptr, this);
    this->Disconnect(EVT_GO_TO_NAV_ITEM, wxCommandEventHandler(MainFrame::OnGoToNavItem), nullptr, this);
    this->Disconnect(EVT_RECORD_NAV_LOCATION, wxCommandEventHandler(MainFrame::OnRecordNavLocation), nullptr, this);
    this->Disconnect(EVT_RENAME_NAV_ITEM, wxCommandEventHandler(MainFrame::OnRenameNavItem), nullptr, this);
    this->Disconnect(EVT_DELETE_NAV_ITEM, wxCommandEventHandler(MainFrame::OnDeleteNavItem), nullptr, this);
    this->Disconnect(EVT_ADD_NAV_ITEM, wxCommandEventHandler(MainFrame::OnAddNavItem), nullptr, this);
    this->Disconnect(EVT_REBUILD_NAV_TREE, wxCommandEventHandler(MainFrame::OnRebuildNavTree), nullptr, this);

    delete m_imgs;
    delete m_imgs32;
}

void MainFrame::OnExit(wxCommandEvent& event)
{
    Close();
    event.Skip();
}

void MainFrame::OnAbout(wxCommandEvent& event)
{
    wxUnusedVar(event);
    wxAboutDialogInfo info;
    wxIcon icn;
    icn.CopyFromBitmap(m_imgs32->GetImage("msword"));
    info.SetIcon(icn);
    info.SetName(_("Landstalker Editor"));
    info.SetVersion(_("1.0.0 beta"));
    info.SetWebSite(_("https://github.com/lordmir/landstalker_editor"), _("GitHub"));
    info.AddDeveloper(_("LordMir <hase@redfern.xyz>"));
    info.SetDescription(_("User Guide: https://github.com/lordmir/landstalker_editor/wiki/"));
    ::wxAboutBox(info);
    event.Skip();
}

void MainFrame::ShowRomOpenWarning()
{
    if (m_config != nullptr && !m_config->ReadBool("/warnings/show_rom_open_warning", true))
    {
        return;
    }

    wxDialog dlg(this, wxID_ANY, "Opening ROM");
    wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);
    wxBoxSizer* msg_sizer = new wxBoxSizer(wxHORIZONTAL);
    msg_sizer->Add(new wxStaticBitmap(&dlg, wxID_ANY, wxArtProvider::GetBitmap(wxART_WARNING, wxART_MESSAGE_BOX)),
        0, wxALL | wxALIGN_TOP, 10);

    wxBoxSizer* text_sizer = new wxBoxSizer(wxVERTICAL);
    text_sizer->Add(new wxStaticText(&dlg, wxID_ANY,
        "You are opening a ROM file directly.\n\n"
        "Loading a non-retail ROM may not work, and not all editor features\n"
        "are available when working from a ROM.\n\n"
        "It is advisable to open a disassembly instead:"), 0, wxBOTTOM, 5);
    text_sizer->Add(new wxHyperlinkCtrl(&dlg, wxID_ANY,
        "https://github.com/lordmir/landstalker_disasm",
        "https://github.com/lordmir/landstalker_disasm"), 0, wxBOTTOM, 5);
    wxCheckBox* dont_show_again = new wxCheckBox(&dlg, wxID_ANY, "Don't show this warning again");
    text_sizer->Add(dont_show_again, 0, wxTOP, 5);
    msg_sizer->Add(text_sizer, 1, wxALL | wxEXPAND, 10);
    sizer->Add(msg_sizer, 1, wxEXPAND, 0);

    wxStdDialogButtonSizer* btnszr = new wxStdDialogButtonSizer();
    wxButton* ok = new wxButton(&dlg, wxID_OK, "OK");
    ok->SetDefault();
    btnszr->AddButton(ok);
    btnszr->Realize();
    sizer->Add(btnszr, 0, wxALL | wxALIGN_RIGHT, 10);

    dlg.SetSizerAndFit(sizer);
    dlg.CentreOnParent();
    dlg.ShowModal();

    if (m_config != nullptr && dont_show_again->GetValue())
    {
        m_config->Write("/warnings/show_rom_open_warning", false);
        m_config->Flush();
    }
}

void MainFrame::OpenRomFile(const wxString& path)
{
    ShowRomOpenWarning();
    if (CloseFiles() != ReturnCode::OK)
        return;
    try
    {
        OpenLabelsFile(path.ToStdString());
        m_rom.load_from_file(static_cast<std::string>(path));
        auto game = std::make_shared<Landstalker::GameData>();
        {
            auto future = std::async(std::launch::async, [this, game] { return game->Open(m_rom); });
            auto dialog = wxProgressDialog("Opening ROM", "Reading data from ROM", 100, this);
            do
            {
                auto progress = game->GetProgress();
                dialog.Update(static_cast<int>(5.0 + progress.second * 90.0), progress.first);

            } while (future.wait_for(std::chrono::milliseconds(100)) != std::future_status::ready);
            if (!future.get())
            {
                throw std::runtime_error("Error opening ROM");
            }
            if (!game->IsReady())
            {
                throw std::runtime_error("Error opening ROM");
            }
            dialog.Update(99, "Preparing User Interface");
            m_g = std::move(game);
            this->SetLabel("Landstalker Editor - " + m_rom.get_description());
            m_asmfile = false;
            m_built_rom = path;
            AssemblyBuilderDialog::SetProjectRegion(AssemblyAssets::Region(m_rom));
            InitUI();
            m_filehistory->AddFileToHistory(path);
        }
    }
    catch (const std::exception& e)
    {
        CloseFiles(true);
        wxMessageBox(e.what());
    }
    SetMode(Mode::NONE);
}

static std::shared_ptr<Landstalker::GameData> LoadAssembly(wxWindow* parent, const wxString& path)
{
    auto game = std::make_shared<Landstalker::GameData>();
    const auto source = path.ToStdString();
    auto future = std::async(std::launch::async, [game, source] { return game->Open(source); });
    wxProgressDialog dialog("Opening ASM", "Reading data from ASM", 100, parent);
    do
    {
        auto progress = game->GetProgress();
        dialog.Update(static_cast<int>(5.0 + progress.second * 90.0), progress.first);
    } while (future.wait_for(std::chrono::milliseconds(100)) != std::future_status::ready);
    if (!future.get() || !game->IsReady())
        throw std::runtime_error("Error opening ASM");
    dialog.Update(99, "Preparing User Interface");
    return game;
}

void MainFrame::ActivateAssembly(const wxString& path, std::shared_ptr<Landstalker::GameData> game)
{
    m_g = std::move(game);
    m_asmfile = true;
    m_last_asm = wxFileName(path).GetPath();
    SetLabel("Landstalker Editor - " + path);
    InitUI();
}

void MainFrame::OpenAsmFile(const wxString& path)
{
    if (CloseFiles() != ReturnCode::OK)
        return;
    try
    {
        const auto project = std::filesystem::path(path.ToStdString()).parent_path();
        AssemblyBuilderDialog::SetProjectRegionFromAsm(path);
        if (!AssemblyBuilderDialog::PrepareAssemblyAssets(this, path))
            return;
        OpenLabelsFile(project.string());
        ActivateAssembly(path, LoadAssembly(this, path));
        m_filehistory->AddFileToHistory(path);
    }
    catch (const std::exception& e)
    {
        CloseFiles(true);
        wxMessageBox(e.what());
    }
}

void MainFrame::InitUI()
{
    wxWindowUpdateLocker lock(this);
    m_browser->DeleteAllItems();
    m_browser->SetImageList(m_imgs);
    // The grid is about to be emptied, so first drop every editor's claim on it.
    // SetGameData below posts properties-update events, and an editor whose flag still
    // said "my properties are in the grid" would dereference entries that no longer
    // exist once those events land.
    for (const auto& editor : m_editors)
    {
        editor.second->ClearProperties(*m_properties);
    }
    m_properties->GetGrid()->Clear();
    for (const auto& editor : m_editors)
    {
        editor.second->SetGameData(m_g);
    }
    SetMode(Mode::NONE);

    const int str_img = m_imgs->GetIdx("string");
    const int img_img = m_imgs->GetIdx("image");
    const int ts_img = m_imgs->GetIdx("tileset");
    const int ats_img = m_imgs->GetIdx("ats");
    const int fonts_img = m_imgs->GetIdx("fonts");
    const int bs_img = m_imgs->GetIdx("big_tiles");
    const int pal_img = m_imgs->GetIdx("palette");
    const int rm_img = m_imgs->GetIdx("room");
    const int spr_img = m_imgs->GetIdx("sprite");
    const int ent_img = m_imgs->GetIdx("entity");
    const int scr_img = m_imgs->GetIdx("script");
    const int bscr_img = m_imgs->GetIdx("bscript");
    const int data_img = m_imgs->GetIdx("data");
    const int dtable_img = m_imgs->GetIdx("data_table");
    const int stable_img = m_imgs->GetIdx("stable");
    const int mixer_img = m_imgs->GetIdx("mixer");
    const int sound_img = m_imgs->GetIdx("sound");
    const int music_img = m_imgs->GetIdx("music");
    const int kbd_img = m_imgs->GetIdx("kbd");
    const int asm_img = m_imgs->GetIdx("asm");
    const int chars_img = m_imgs->GetIdx("chars");

    wxTreeItemId nodeRoot = m_browser->AddRoot("");
    wxTreeItemId nodeS = m_browser->AppendItem(nodeRoot, "Strings", str_img, str_img, new TreeNodeData());
    wxTreeItemId nodeScript = m_browser->AppendItem(nodeRoot, "Script", scr_img, scr_img, new TreeNodeData());
    wxTreeItemId nodeData = m_browser->AppendItem(nodeRoot, "Data", data_img, data_img, new TreeNodeData());
    wxTreeItemId nodeP = m_browser->AppendItem(nodeRoot, "Palettes", pal_img, pal_img, new TreeNodeData());
    wxTreeItemId nodeG = m_browser->AppendItem(nodeRoot, "Graphics", img_img, img_img, new TreeNodeData());
    wxTreeItemId nodeGF = m_browser->AppendItem(nodeG, "Fonts", fonts_img, fonts_img, new TreeNodeData());
    wxTreeItemId nodeGU = m_browser->AppendItem(nodeG, "User Interface", ts_img, ts_img, new TreeNodeData());
    wxTreeItemId nodeGS = m_browser->AppendItem(nodeG, "Status Effects", ts_img, ts_img, new TreeNodeData());
    wxTreeItemId nodeGW = m_browser->AppendItem(nodeG, "Sword Effects", ts_img, ts_img, new TreeNodeData());
    wxTreeItemId nodeGE = m_browser->AppendItem(nodeG, "End Credits", img_img, img_img, new TreeNodeData());
    wxTreeItemId nodeGI = m_browser->AppendItem(nodeG, "Island Map", img_img, img_img, new TreeNodeData());
    wxTreeItemId nodeGL = m_browser->AppendItem(nodeG, "Lithograph", img_img, img_img, new TreeNodeData());
    wxTreeItemId nodeGT = m_browser->AppendItem(nodeG, "Title Screen", img_img, img_img, new TreeNodeData());
    wxTreeItemId nodeGSe = m_browser->AppendItem(nodeG, "Sega Logo", img_img, img_img, new TreeNodeData());
    wxTreeItemId nodeGC = m_browser->AppendItem(nodeG, "Climax Logo", img_img, img_img, new TreeNodeData());
    wxTreeItemId nodeGLo = m_browser->AppendItem(nodeG, "Load Game", img_img, img_img, new TreeNodeData());
    wxTreeItemId nodeTs = m_browser->AppendItem(nodeRoot, "Tilesets", ts_img, ts_img, new TreeNodeData());
    wxTreeItemId nodeBs = m_browser->AppendItem(nodeRoot, "Blocksets", bs_img, bs_img, new TreeNodeData());
    const auto nodeRooms = InsertNavItem(L"Rooms", rm_img);
    InsertNavItem(L"Entities", ent_img, TreeNodeData::Node::ENTITY, -1);
    const auto nodeSprites = InsertNavItem(L"Sprites", spr_img);
    wxTreeItemId nodeAudio = m_browser->AppendItem(nodeRoot, "Audio", sound_img, sound_img, new TreeNodeData());
    if (m_asmfile)
    {
        wxTreeItemId nodeAsm = m_browser->AppendItem(nodeRoot, "Assembly", asm_img, asm_img, new TreeNodeData());
        // The cutscene action code (dialogueactions.asm) - the actual code a cutscene index runs.
        if (m_g->GetScriptData()->GetCutsceneActions() && m_g->GetScriptData()->GetCutsceneActions()->IsValid())
        {
            m_browser->AppendItem(nodeAsm, "Cutscenes", asm_img, asm_img, new TreeNodeData(TreeNodeData::Node::CUTSCENE_ACTIONS));
        }
        // The behaviour trigger action code (triggeractions.asm) - what a WaitForCondition runs.
        if (m_g->GetScriptData()->GetTriggerActions() && m_g->GetScriptData()->GetTriggerActions()->IsValid())
        {
            m_browser->AppendItem(nodeAsm, "Trigger Actions", asm_img, asm_img, new TreeNodeData(TreeNodeData::Node::TRIGGER_ACTIONS));
        }
        // The per-room fixup chain (customroomactions1/2.asm) - also reachable from the room editor overlay.
        if (m_g->GetScriptData()->GetRoomActions() && m_g->GetScriptData()->GetRoomActions()->IsValid())
        {
            m_browser->AppendItem(nodeAsm, "Room Actions", asm_img, asm_img, new TreeNodeData(TreeNodeData::Node::ROOM_ACTIONS));
        }
        // The item pre-use / post-use handlers (itemuse1/2.asm + itempostuse.asm).
        if (m_g->GetScriptData()->GetItemUse() && m_g->GetScriptData()->GetItemUse()->IsValid())
        {
            m_browser->AppendItem(nodeAsm, "Item Use", asm_img, asm_img, new TreeNodeData(TreeNodeData::Node::ITEM_USE));
        }
    }
    // A single leaf that opens the entity editor; -1 tells it to keep its current selection.

    // InsertNavItem resolves a path by walking the tree, scanning every sibling with a
    // GetItemText call to see whether the entry already exists and again to find where it
    // goes. That is fine for adding one item, but it makes a bulk build quadratic: the last
    // of the 800-odd rooms rescans all 800 of its siblings, twice over. The parent is
    // already known in the loops below, so this appends straight to it, with a local
    // path-keyed index replacing the sibling scans. It keeps the rest of InsertNavItem's
    // behaviour: slashes in a display name nest the entry inside folders, and entries that
    // share a full name fold onto the first one.
    const auto append_leaf = [&](const std::optional<wxTreeItemId>& parent,
        std::map<std::wstring, wxTreeItemId>& index, const std::wstring& name, int img,
        const TreeNodeData::Node& type, int value)
    {
        static const int CLOSED_FOLDER_ICON = m_imgs->GetIdx("closed_folder");
        static const int OPEN_FOLDER_ICON = m_imgs->GetIdx("open_folder");
        if (!parent)
        {
            return;
        }
        wxTreeItemId at = *parent;
        std::wstring path;
        std::size_t start = 0;
        while (true)
        {
            const auto sep = name.find(L'/', start);
            const bool last = (sep == std::wstring::npos);
            const std::wstring part = last ? name.substr(start) : name.substr(start, sep - start);
            path += (path.empty() ? L"" : L"/") + part;
            const auto existing = index.find(path);
            if (existing != index.end())
            {
                if (last)
                {
                    return;
                }
                at = existing->second;
            }
            else if (last)
            {
                at = m_browser->AppendItem(at, part, img, img, new TreeNodeData(type, value, img, false));
                index.emplace(path, at);
            }
            else
            {
                at = m_browser->AppendItem(at, part, CLOSED_FOLDER_ICON, CLOSED_FOLDER_ICON,
                    new TreeNodeData(TreeNodeData::Node::BASE, 0, CLOSED_FOLDER_ICON, false));
                m_browser->SetItemImage(at, OPEN_FOLDER_ICON, wxTreeItemIcon_Expanded);
                m_browser->SetItemImage(at, OPEN_FOLDER_ICON, wxTreeItemIcon_SelectedExpanded);
                index.emplace(path, at);
            }
            if (last)
            {
                return;
            }
            start = sep + 1;
        }
    };
    std::map<std::wstring, wxTreeItemId> room_index;
    std::map<std::wstring, wxTreeItemId> sprite_index;
    std::map<std::wstring, wxTreeItemId> music_index;
    std::map<std::wstring, wxTreeItemId> sfx_index;

    m_browser->AppendItem(nodeScript, "Main Script", stable_img, stable_img, new TreeNodeData(TreeNodeData::Node::SCRIPT));
    if (m_g->GetScriptData()->HasTables())
    {
        // One item per script target - entry navigation lives inside the tree editor itself.
        m_browser->AppendItem(nodeScript, "Shops", scr_img, scr_img, new TreeNodeData(TreeNodeData::Node::SCRIPT_TABLE, static_cast<std::size_t>(ScriptTableTreeCategory::SHOP) << 16));
        m_browser->AppendItem(nodeScript, "Special Items", scr_img, scr_img, new TreeNodeData(TreeNodeData::Node::SCRIPT_TABLE, static_cast<std::size_t>(ScriptTableTreeCategory::ITEM) << 16));
        m_browser->AppendItem(nodeScript, "Characters", scr_img, scr_img, new TreeNodeData(TreeNodeData::Node::SCRIPT_TABLE, static_cast<std::size_t>(ScriptTableTreeCategory::CHARACTER) << 16));
        // The script-VM cutscene dialogue scripts. Named "Cutscene Scripts" to distinguish them
        // from the "Cutscenes" (dialogueactions) dispatch code below - see
        // [[cutscene-two-layer-architecture]].
        m_browser->AppendItem(nodeScript, "Cutscene Scripts", scr_img, scr_img, new TreeNodeData(TreeNodeData::Node::SCRIPT_TABLE, static_cast<std::size_t>(ScriptTableTreeCategory::CUTSCENE) << 16));
        m_browser->AppendItem(nodeScript, "Progress Flags", dtable_img, dtable_img, new TreeNodeData(TreeNodeData::Node::PROGRESS_FLAGS));
    }
    // A single top-level leaf (placed directly below "Script") that opens the behaviour script
    // editor; -1 tells it to keep its current selection (script navigation lives in the editor's
    // own left-hand list, like the entity editor's).
    m_browser->InsertItem(nodeRoot, nodeScript, "Entity Scripts", bscr_img, bscr_img,
        new TreeNodeData(TreeNodeData::Node::BEHAVIOUR_SCRIPT, static_cast<std::size_t>(-1)));

    m_browser->AppendItem(nodeData, "Character Sound Effects", dtable_img, dtable_img, new TreeNodeData(TreeNodeData::Node::CHARACTER_SFX));
    m_browser->AppendItem(nodeData, "Room Constants", dtable_img, dtable_img, new TreeNodeData(TreeNodeData::Node::ROOM_CONSTANTS));
    m_browser->AppendItem(nodeData, "Inventory Layout", dtable_img, dtable_img, new TreeNodeData(TreeNodeData::Node::INVENTORY_LAYOUT));
    m_browser->AppendItem(nodeData, "Equip Layout", dtable_img, dtable_img, new TreeNodeData(TreeNodeData::Node::EQUIP_LAYOUT));
    m_browser->AppendItem(nodeData, "Input Table", dtable_img, dtable_img, new TreeNodeData(TreeNodeData::Node::INPUT_TABLE));
    m_browser->AppendItem(nodeData, "Friday Animations", dtable_img, dtable_img, new TreeNodeData(TreeNodeData::Node::FRIDAY_ANIMATION));
    m_browser->AppendItem(nodeData, "Damage Constants", dtable_img, dtable_img, new TreeNodeData(TreeNodeData::Node::DAMAGE_CONSTANTS));

    const auto nodeMusic = InsertNavItem(L"Audio/Music", music_img);
    const auto nodeSfx = InsertNavItem(L"Audio/SFX", music_img);
    m_browser->AppendItem(nodeAudio, "Samples", sound_img, sound_img, new TreeNodeData(TreeNodeData::Node::AUDIO_SAMPLES));
    m_browser->AppendItem(nodeAudio, "Bank Mapping", music_img, music_img, new TreeNodeData(TreeNodeData::Node::AUDIO_BANK_MAPPING));
    m_browser->AppendItem(nodeAudio, "YM Instruments", kbd_img, kbd_img, new TreeNodeData(TreeNodeData::Node::YM_INSTRUMENTS));
    m_browser->AppendItem(nodeAudio, "Instrument Parameters", mixer_img, mixer_img, new TreeNodeData(TreeNodeData::Node::INSTRUMENT_PARAMS));

    m_browser->AppendItem(nodeS, "Compressed Strings", str_img, str_img, new TreeNodeData(TreeNodeData::Node::STRING,
        static_cast<int>(Landstalker::StringData::Type::MAIN)));
    m_browser->AppendItem(nodeS, "Character Names", str_img, str_img, new TreeNodeData(TreeNodeData::Node::STRING,
        static_cast<int>(Landstalker::StringData::Type::NAMES)));
    m_browser->AppendItem(nodeS, "Special Character Names", str_img, str_img, new TreeNodeData(TreeNodeData::Node::STRING,
        static_cast<int>(Landstalker::StringData::Type::SPECIAL_NAMES)));
    m_browser->AppendItem(nodeS, "Default Character Name", str_img, str_img, new TreeNodeData(TreeNodeData::Node::STRING,
        static_cast<int>(Landstalker::StringData::Type::DEFAULT_NAME)));
    m_browser->AppendItem(nodeS, "Item Names", str_img, str_img, new TreeNodeData(TreeNodeData::Node::STRING,
        static_cast<int>(Landstalker::StringData::Type::ITEM_NAMES)));
    m_browser->AppendItem(nodeS, "Menu Strings", str_img, str_img, new TreeNodeData(TreeNodeData::Node::STRING,
        static_cast<int>(Landstalker::StringData::Type::MENU)));
    m_browser->AppendItem(nodeS, "Intro Strings", str_img, str_img, new TreeNodeData(TreeNodeData::Node::STRING,
        static_cast<int>(Landstalker::StringData::Type::INTRO)));
    m_browser->AppendItem(nodeS, "End Credit Strings", str_img, str_img, new TreeNodeData(TreeNodeData::Node::STRING,
        static_cast<int>(Landstalker::StringData::Type::END_CREDITS)));
    if (m_g->GetStringData()->GetSystemStringCount() > 0)
    {
        m_browser->AppendItem(nodeS, "System Strings", str_img, str_img, new TreeNodeData(TreeNodeData::Node::STRING,
            static_cast<int>(Landstalker::StringData::Type::SYSTEM)));
    }
    m_browser->AppendItem(nodeS, "Character Set", chars_img, chars_img, new TreeNodeData(TreeNodeData::Node::CHARSET));

    m_browser->AppendItem(nodeP, "Room Palettes", pal_img, pal_img, new TreeNodeData(TreeNodeData::Node::PALETTE,
        static_cast<int>(PaletteListFrame::Mode::ROOM)));
    m_browser->AppendItem(nodeP, "Misc Room Palettes", pal_img, pal_img, new TreeNodeData(TreeNodeData::Node::PALETTE,
        static_cast<int>(PaletteListFrame::Mode::ROOM_MISC)));
    m_browser->AppendItem(nodeP, "Sprite Low Palettes", pal_img, pal_img, new TreeNodeData(TreeNodeData::Node::PALETTE,
        static_cast<int>(PaletteListFrame::Mode::SPRITE_LO)));
    m_browser->AppendItem(nodeP, "Sprite High Palettes", pal_img, pal_img, new TreeNodeData(TreeNodeData::Node::PALETTE,
        static_cast<int>(PaletteListFrame::Mode::SPRITE_HI)));
    m_browser->AppendItem(nodeP, "Sprite Projectile Palettes", pal_img, pal_img, new TreeNodeData(TreeNodeData::Node::PALETTE,
        static_cast<int>(PaletteListFrame::Mode::PROJECTILE)));
    m_browser->AppendItem(nodeP, "Equipment Palettes", pal_img, pal_img, new TreeNodeData(TreeNodeData::Node::PALETTE,
        static_cast<int>(PaletteListFrame::Mode::EQUIP)));
    m_browser->AppendItem(nodeP, "Misc Palettes", pal_img, pal_img, new TreeNodeData(TreeNodeData::Node::PALETTE,
        static_cast<int>(PaletteListFrame::Mode::MISC)));

    for (int i = 0; i < 255; ++i)
    {
        if (!m_g->GetSpriteData()->IsSprite(i))
        {
            continue;
        }
        const std::wstring spr_name = Landstalker::SpriteData::GetSpriteDisplayName(i);
        append_leaf(nodeSprites, sprite_index, spr_name, spr_img, TreeNodeData::Node::SPRITE, i);
    }
    // Entities are no longer listed per-item under this node: the "Entities" node opens the
    // entity editor, which carries its own selectable list.

    for (const auto& t : m_g->GetRoomData()->GetTilesets())
    {
        auto ts_node = m_browser->AppendItem(nodeTs, t->GetName(), ts_img, ts_img, new TreeNodeData(TreeNodeData::Node::TILESET));
        for (const auto& at : m_g->GetRoomData()->GetAnimatedTilesets(t->GetName()))
        {
            m_browser->AppendItem(ts_node, at->GetName(), ats_img, ats_img, new TreeNodeData(TreeNodeData::Node::ANIM_TILESET));
        }
        auto pri = m_browser->AppendItem(nodeBs, t->GetName(), bs_img, bs_img, new TreeNodeData(TreeNodeData::Node::BASE));
        for (const auto& bs : m_g->GetRoomData()->GetBlocksetList(t->GetName()))
        {
            m_browser->AppendItem(pri, bs->GetName(), bs_img, bs_img, new TreeNodeData(TreeNodeData::Node::BLOCKSET, (bs->GetIndex().first << 8) | bs->GetIndex().second));
        }
    }

    for (const auto& map : m_g->GetGraphicsData()->GetUIMaps())
    {
        m_browser->AppendItem(nodeGU, map->GetName(), img_img, img_img, new TreeNodeData(TreeNodeData::Node::IMAGE));
    }
    for (const auto& map : m_g->GetStringData()->GetTextboxMaps())
    {
        m_browser->AppendItem(nodeGU, map->GetName(), img_img, img_img, new TreeNodeData(TreeNodeData::Node::IMAGE));
    }
    m_browser->AppendItem(nodeGE, m_g->GetGraphicsData()->GetEndCreditLogosMaps()->GetName(), img_img, img_img, new TreeNodeData(TreeNodeData::Node::IMAGE));
    for (const auto& map : m_g->GetGraphicsData()->GetIslandMapMaps())
    {
        m_browser->AppendItem(nodeGI, map->GetName(), img_img, img_img, new TreeNodeData(TreeNodeData::Node::IMAGE));
    }
    m_browser->AppendItem(nodeGL, m_g->GetGraphicsData()->GetLithographMap()->GetName(), img_img, img_img, new TreeNodeData(TreeNodeData::Node::IMAGE));
    for (const auto& map : m_g->GetGraphicsData()->GetTitleScreenMap())
    {
        m_browser->AppendItem(nodeGT, map->GetName(), img_img, img_img, new TreeNodeData(TreeNodeData::Node::IMAGE));
    }
    m_browser->AppendItem(nodeGC, m_g->GetGraphicsData()->GetClimaxLogoMap()->GetName(), img_img, img_img, new TreeNodeData(TreeNodeData::Node::IMAGE));
    m_browser->AppendItem(nodeGLo, m_g->GetGraphicsData()->GetGameLoadScreenMap()->GetName(), img_img, img_img, new TreeNodeData(TreeNodeData::Node::IMAGE));

    m_browser->AppendItem(nodeGF, m_g->GetRoomData()->GetIntroFont()->GetName(), fonts_img, fonts_img, new TreeNodeData(TreeNodeData::Node::TILESET));
    for (const auto& ts : m_g->GetStringData()->GetFonts())
    {
        m_browser->AppendItem(nodeGF, ts->GetName(), fonts_img, fonts_img, new TreeNodeData(TreeNodeData::Node::TILESET));
    }
    for (const auto& ts : m_g->GetGraphicsData()->GetFonts())
    {
        m_browser->AppendItem(nodeGF, ts->GetName(), fonts_img, fonts_img, new TreeNodeData(TreeNodeData::Node::TILESET));
    }
    for (const auto& ts : m_g->GetGraphicsData()->GetUIGraphics())
    {
        m_browser->AppendItem(nodeGU, ts->GetName(), ts_img, ts_img, new TreeNodeData(TreeNodeData::Node::TILESET));
    }
    for (const auto& ts : m_g->GetGraphicsData()->GetStatusEffects())
    {
        m_browser->AppendItem(nodeGS, ts->GetName(), ts_img, ts_img, new TreeNodeData(TreeNodeData::Node::TILESET));
    }
    for (const auto& ts : m_g->GetGraphicsData()->GetSwordEffects())
    {
        m_browser->AppendItem(nodeGW, ts->GetName(), ts_img, ts_img, new TreeNodeData(TreeNodeData::Node::TILESET));
    }
    m_browser->AppendItem(nodeGE, m_g->GetGraphicsData()->GetEndCreditLogosTiles()->GetName(), ts_img, ts_img, new TreeNodeData(TreeNodeData::Node::TILESET));
    for (const auto& ts : m_g->GetGraphicsData()->GetIslandMapTiles())
    {
        m_browser->AppendItem(nodeGI, ts->GetName(), ts_img, ts_img, new TreeNodeData(TreeNodeData::Node::TILESET));
    }
    m_browser->AppendItem(nodeGL, m_g->GetGraphicsData()->GetLithographTiles()->GetName(), ts_img, ts_img, new TreeNodeData(TreeNodeData::Node::TILESET));
    for (const auto& ts : m_g->GetGraphicsData()->GetTitleScreenTiles())
    {
        m_browser->AppendItem(nodeGT, ts->GetName(), ts_img, ts_img, new TreeNodeData(TreeNodeData::Node::TILESET));
    }
    m_browser->AppendItem(nodeGSe, m_g->GetGraphicsData()->GetSegaLogoTiles()->GetName(), ts_img, ts_img, new TreeNodeData(TreeNodeData::Node::TILESET));
    m_browser->AppendItem(nodeGC, m_g->GetGraphicsData()->GetClimaxLogoTiles()->GetName(), ts_img, ts_img, new TreeNodeData(TreeNodeData::Node::TILESET));
    for (const auto& ts : m_g->GetGraphicsData()->GetGameLoadScreenTiles())
    {
        m_browser->AppendItem(nodeGLo, ts->GetName(), ts_img, ts_img, new TreeNodeData(TreeNodeData::Node::TILESET));
    }

    for (const auto& room : m_g->GetRoomData()->GetRoomlist())
    {
        append_leaf(nodeRooms, room_index, room->GetDisplayName(), rm_img,
            TreeNodeData::Node::ROOM, room->index);
    }

    // append_leaf folds a duplicate path onto the first item with that name, so two pool entries
    // that happen to share a display name (most often after a manual rename) get disambiguated
    // here to keep both reachable from the tree - this only affects the tree label, not the
    // underlying pool entry's own name.
    std::map<std::wstring, int> music_name_counts;
    const auto& music_pool = m_g->GetMusicData()->GetMusicTrackPool();
    for (std::size_t i = 0; i < music_pool.size(); ++i)
    {
        std::wstring name = music_pool[i].name.empty() ? L"(unnamed)" : wxString(music_pool[i].name).ToStdWstring();
        const int count = ++music_name_counts[name];
        if (count > 1)
        {
            name += L" (" + std::to_wstring(count) + L")";
        }
        append_leaf(nodeMusic, music_index, name, music_img, TreeNodeData::Node::MUSIC_TRACK, i);
    }
    std::map<std::wstring, int> sfx_name_counts;
    const auto& sfx_pool = m_g->GetMusicData()->GetSfxPool();
    for (std::size_t i = 0; i < sfx_pool.size(); ++i)
    {
        std::wstring name = sfx_pool[i].name.empty() ? L"(unnamed)" : wxString(sfx_pool[i].name).ToStdWstring();
        const int count = ++sfx_name_counts[name];
        if (count > 1)
        {
            name += L" (" + std::to_wstring(count) + L")";
        }
        append_leaf(nodeSfx, sfx_index, name, music_img, TreeNodeData::Node::SFX_ENTRY, i);
    }

    SortNavItems(m_browser->GetRootItem());

    m_mnu_save_as_asm->Enable(!m_assets);
    m_mnu_save_assets->Enable(true);
    m_mnu_save_to_rom->Enable(!m_assets);
    if (m_assets)
    {
        m_mnu_save->Enable(true);
        m_mnu_build_asm->Enable(false);
        m_mnu_run_emu->Enable(false);
    }
    else if (m_asmfile)
    {
        m_mnu_build_asm->Enable(true);
    }
    else
    {
        m_mnu_run_emu->Enable(true);
    }
    // Rebuilding the tree drops its selection, so the quick asset buttons go dormant
    // until something is highlighted again.
    UpdateAssetButtons();
}

void MainFrame::InitConfig()
{
    AssemblyBuilderDialog::InitConfig(m_config);
    GetRoomEditor()->SetDirectionInputMode(ApplicationPreferencesDialog::LoadDirectionInputMode(m_config));
}

MainFrame::ReturnCode MainFrame::Save() try
{
    if (m_assets)
        return SaveAssets(m_last) ? ReturnCode::OK : ReturnCode::CANCELLED;
    if (m_last_was_asm == true)
    {
        return SaveAsAsm(m_last.ToStdString());
    }
    else
    {
        return SaveToRom(m_last.ToStdString());
    }
}
catch (const std::exception& e)
{
    wxMessageBox(wxString("Failed to save project: ") + e.what(), "Save", wxOK | wxICON_ERROR, this);
    return ReturnCode::ERR;
}

MainFrame::ReturnCode MainFrame::SaveLabelsFile(std::string path)
{
    std::filesystem::path path_obj = std::filesystem::path(path);
    if (std::filesystem::is_directory(path_obj))
    {
        path_obj /= "landstalker_labels.yaml";
    }
    else
    {
        std::string prefix = path_obj.has_stem() ? path_obj.stem().string() : "landstalker";
        path_obj = path_obj.replace_filename(prefix + "_labels.yaml");
    }
    Landstalker::Labels::SaveData(path_obj.string());
    return ReturnCode::OK;
}

MainFrame::ReturnCode MainFrame::SaveAsAsm(std::string path)
{
    if (path.empty())
    {
        wxDirDialog dlg(this, "Select Output Directory to Write Assembly...", "", wxDD_DEFAULT_STYLE);
        if (dlg.ShowModal() != wxID_OK)
        {
            return ReturnCode::CANCELLED;
        }
        path = dlg.GetPath().ToStdString();
    }
    if (m_g)
    {
        // An editor can be holding an uncommitted edit (e.g. an open in-place cell editor -
        // reaching this menu item doesn't move focus, so it never commits itself); flush
        // everything into the game data before it is snapshotted to disk.
        for (const auto& editor : m_editors)
        {
            editor.second->CommitPendingEdits();
        }
        AssemblyBuilderDialog bdlg(this, path, m_g, AssemblyBuilderDialog::Func::SAVE_ASM,
            m_asmfile ? nullptr : std::make_shared<Landstalker::Rom>(m_rom));
        bdlg.ShowModal();
        if (!bdlg.DidOperationSucceed())
            return ReturnCode::ERR;
        SaveLabelsFile(path);
        const auto source = bdlg.GetSavedAssemblyPath();
        if (!m_asmfile)
        {
            // Keep the ROM session alive until the exported project, including
            // assembly-only script tables, has loaded successfully.
            std::shared_ptr<Landstalker::GameData> assembly;
            try
            {
                assembly = LoadAssembly(this, source);
            }
            catch (const std::exception& error)
            {
                wxMessageBox("The assembly was saved, but could not be opened. "
                             "The ROM project is still open.\n\n" + source + "\n" + error.what(),
                             "Unable to open saved assembly", wxOK | wxICON_ERROR, this);
                return ReturnCode::OK;
            }
            CloseFiles(true);
            AssemblyBuilderDialog::SetProjectRegionFromAsm(source);
            ActivateAssembly(source, std::move(assembly));
            m_filehistory->AddFileToHistory(source);
        }
        else
        {
            // Saving an existing assembly keeps the active editor and selection.
            m_g->Landstalker::DataManager::Open(std::filesystem::path(path) / m_g->GetAsmFilename().filename());
            m_last_asm = path;
        }
        m_last = path;
        m_last_was_asm = true;
        m_mnu_save->Enable(true);

        const auto built = bdlg.GetBuiltRomName();
        if (!built.empty())
        {
            wxFileName romfile(path, built);
            if (romfile.FileExists())
            {
                m_built_rom = romfile.GetFullPath();
                m_mnu_run_emu->Enable(true);
            }
        }
        return ReturnCode::OK;
    }
    return ReturnCode::ERR;
}

MainFrame::ReturnCode MainFrame::SaveToRom(std::string path)
{
    if (m_rom.size() == 0)
    {
        // No ROM loaded, load one in now
        wxFileDialog fdlog(this, "Open existing ROM", "", "",
            "ROM files (*.bin; *.md)|*.bin;*.md|"
            "All files (*.*)|*.*",
            wxFD_OPEN | wxFD_FILE_MUST_EXIST);
        if (fdlog.ShowModal() == wxID_OK)
        {
            m_rom.load_from_file(fdlog.GetPath().ToStdString());
        }
        else
        {
            return ReturnCode::CANCELLED;
        }
    }
    if (path.empty())
    {
        wxFileDialog fdlog(this, "Save new ROM as", "", "",
            "ROM files (*.bin; *.md)|*.bin;*.md|"
            "All files (*.*)|*.*",
            wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
        if (fdlog.ShowModal() != wxID_OK)
        {
            return ReturnCode::CANCELLED;
        }
        path = fdlog.GetPath().ToStdString();
    }
    if (m_g)
    {
        for (const auto& editor : m_editors)
        {
            editor.second->CommitPendingEdits();
        }
        auto dlg = AssemblyBuilderDialog(this, path, m_g, AssemblyBuilderDialog::Func::INJECT, std::make_shared<Landstalker::Rom>(m_rom));
        dlg.ShowModal();
        if (dlg.DidOperationSucceed() && wxFileName(path).Exists())
        {
            SaveLabelsFile(path);
            m_built_rom = path;
            m_last = path;
            m_last_was_asm = false;
            m_mnu_run_emu->Enable(true);
            m_mnu_save->Enable(true);
            if (m_g->GetStringData())
            {
                auto charset_path = std::filesystem::path(path);
                charset_path.replace_filename(charset_path.stem().string() + "_charset.yaml");
                if (!m_g->GetStringData()->SaveCharsets(charset_path))
                    throw std::runtime_error("Could not save " + charset_path.string());
            }
            return ReturnCode::OK;
        }
    }
    return ReturnCode::ERR;
}

void MainFrame::OnStatusBarInit(wxCommandEvent& event)
{
	EditorFrame* frame = static_cast<EditorFrame*>(event.GetClientData());
	if (frame && frame == m_activeEditor)
	{
		frame->InitStatusBar(*m_statusbar);
		m_statusEditor = frame;
	}
	event.Skip();
}

void MainFrame::OnStatusBarUpdate(wxCommandEvent& event)
{
	EditorFrame* frame = static_cast<EditorFrame*>(event.GetClientData());
	if (frame && frame == m_activeEditor && frame == m_statusEditor)
	{
		frame->UpdateStatusBar(*m_statusbar, event);
	}
	event.Skip();
}

void MainFrame::OnStatusBarClear(wxCommandEvent& event)
{
	EditorFrame* frame = static_cast<EditorFrame*>(event.GetClientData());
	if (frame && (!m_statusEditor || frame == m_statusEditor))
	{
		m_statusEditor = nullptr;
		frame->ClearStatusBar(*m_statusbar);
	}
	event.Skip();
}

void MainFrame::OnStatusBarClick(wxMouseEvent& event)
{
	if (m_activeEditor && m_activeEditor == m_statusEditor)
	{
		for (int field = 0; field < static_cast<int>(this->m_statusbar->GetFieldsCount()); ++field)
		{
			wxRect rect;
			if (this->m_statusbar->GetFieldRect(field, rect) && rect.Contains(event.GetPosition()))
			{
				m_activeEditor->OnStatusBarClick(*this->m_statusbar, field);
				break;
			}
		}
	}
	event.Skip();
}

void MainFrame::OnPropertiesInit(wxCommandEvent& event)
{
	EditorFrame* frame = static_cast<EditorFrame*>(event.GetClientData());
    if (!frame || frame != m_activeEditor)
        return;
    wxWindowUpdateLocker lock(m_properties);
    frame->InitProperties(*this->m_properties);
	event.Skip();
}

void MainFrame::OnPropertiesUpdate(wxCommandEvent& event)
{
	EditorFrame* frame = static_cast<EditorFrame*>(event.GetClientData());
    if (frame && frame == m_activeEditor && m_properties->GetGrid())
    {
        // Freeze only the property pane. Freezing the whole frame forces a complete
        // repaint - navigation tree included - on every thaw, which showed up as the
        // browser flashing each time an editor refreshed its properties.
        wxWindowUpdateLocker lock(m_properties);
        frame->UpdateProperties(*this->m_properties);
    }
	event.Skip();
}

void MainFrame::OnPropertiesClear(wxCommandEvent& event)
{
	EditorFrame* frame = static_cast<EditorFrame*>(event.GetClientData());
    if (!frame)
        return;
    wxWindowUpdateLocker lock(m_properties);
    frame->ClearProperties(*this->m_properties);
	event.Skip();
}

void MainFrame::OnPropertyChange(wxPropertyGridEvent& event)
{
	if (m_activeEditor != nullptr)
	{
		m_activeEditor->OnPropertyChange(event);
	}
	event.Skip();
}

void MainFrame::OnMenuInit(wxCommandEvent& event)
{
	EditorFrame* frame = static_cast<EditorFrame*>(event.GetClientData());
    // Freeze only the editor host: the toolbars being rebuilt live inside it, and thawing
    // the whole frame repainted the navigation tree - the visible flash on editor open.
    if (!frame || frame != m_activeEditor)
        return;
    wxWindowUpdateLocker lock(m_mainwin);
    frame->InitMenu(*this->m_menubar, *m_imgs);
	event.Skip();
}

void MainFrame::OnMenuClear(wxCommandEvent& event)
{
	EditorFrame* frame = static_cast<EditorFrame*>(event.GetClientData());
    if (!frame)
        return;
    wxWindowUpdateLocker lock(m_mainwin);
    frame->ClearMenu(*this->m_menubar);
	event.Skip();
}

void MainFrame::OnMenuClick(wxCommandEvent& event)
{
	if (m_activeEditor != nullptr)
	{
        // Editor callbacks use wxMenuEvent, while wxEVT_MENU delivers wxCommandEvent.
        wxMenuEvent menuEvent(wxEVT_MENU, event.GetId());
        menuEvent.SetEventObject(event.GetEventObject());
        m_activeEditor->OnMenuClick(menuEvent);
	}
	event.Skip();
}

void MainFrame::OnPaneClose(wxAuiManagerEvent& event)
{
	if (m_activeEditor != nullptr)
	{
        auto* pane = event.GetPane();
        if (!pane)
            return;
		pane->Hide();
		m_activeEditor->UpdateUI();
	}
	event.Skip();
}

void MainFrame::OnGoToNavItem(wxCommandEvent& event)
{
    GoToNavItem(std::wstring(event.GetString()), event.GetInt());
}

void MainFrame::OnRenameNavItem(wxCommandEvent& event)
{
    std::wstring combined(event.GetString().ToStdWstring());
    const auto pos = combined.find(L'\1');
    if (pos == std::wstring::npos || pos == 0 || pos + 1 == combined.size())
        return;
    std::wstring new_path(combined.substr(0, pos));
    std::wstring old_path(combined.substr(pos + 1));
    
    RenameNavItem(old_path, new_path);
}

void MainFrame::OnDeleteNavItem(wxCommandEvent& event)
{
    DeleteNavItem(event.GetString().ToStdWstring());
}

void MainFrame::OnAddNavItem(wxCommandEvent& event)
{
    AddNavItem(event.GetString().ToStdWstring(), event.GetExtraLong(), static_cast<TreeNodeData::Node>(event.GetId()), event.GetInt(), false);
}

void MainFrame::OnRebuildNavTree(wxCommandEvent& event)
{
    if (!m_g)
    {
        return;
    }
    // Adding, deleting or moving a room or tileset renumbers every entry after it, so
    // patching individual tree items cannot get this right - the tree is built again from
    // the game data. This closes the open editor, hence reopening afterwards.
    const int room = event.GetInt();
    const std::wstring path = event.GetString().ToStdWstring();
    InitUI();
    // A path names the item to land on outright, for the trees where a number cannot -
    // tilesets and their animations are identified by name, not by position.
    if (!path.empty())
    {
        GoToNavItem(path, room);
    }
    else if (room >= 0 && room < static_cast<int>(m_g->GetRoomData()->GetRoomCount()))
    {
        GoToNavItem(std::wstring(L"Rooms/") + m_g->GetRoomData()->GetRoomDisplayName(static_cast<uint16_t>(room)), room);
    }
}

MainFrame::AssetSelection MainFrame::GetAssetSelection()
{
    AssetSelection sel;
    if (!m_g || (m_browser == nullptr))
    {
        return sel;
    }
    const auto item = m_browser->GetSelection();
    if (!item.IsOk())
    {
        return sel;
    }
    // The top-level ancestor names the category. Node types alone can't: TILESET nodes,
    // for instance, also stand for fonts and UI graphics under the Graphics branch.
    const auto root = m_browser->GetRootItem();
    auto top = item;
    while (top.IsOk() && (top != root) && (m_browser->GetItemParent(top) != root))
    {
        top = m_browser->GetItemParent(top);
    }
    if (!top.IsOk() || (top == root))
    {
        return sel;
    }
    const wxString category = m_browser->GetItemText(top);
    if (category == "Tilesets")
    {
        sel.category = AssetSelection::Category::TILESET;
    }
    else if (category == "Blocksets")
    {
        sel.category = AssetSelection::Category::BLOCKSET;
    }
    else if (category == "Rooms")
    {
        sel.category = AssetSelection::Category::ROOM;
    }
    else if (category == "Sprites")
    {
        sel.category = AssetSelection::Category::SPRITE;
    }
    else
    {
        return sel;
    }
    // The element the highlight refers to: the item itself, or - for nodes nested under
    // one, like sprite frames - the nearest ancestor that is an element of the category.
    for (auto node = item; node.IsOk() && (node != root); node = m_browser->GetItemParent(node))
    {
        const auto* data = static_cast<TreeNodeData*>(m_browser->GetItemData(node));
        if (data == nullptr)
        {
            continue;
        }
        switch (data->GetNodeType())
        {
        case TreeNodeData::Node::TILESET:
        case TreeNodeData::Node::ANIM_TILESET:
            if (sel.category == AssetSelection::Category::TILESET)
            {
                sel.name = m_browser->GetItemText(node).ToStdString();
                return sel;
            }
            break;
        case TreeNodeData::Node::BLOCKSET:
            if (sel.category == AssetSelection::Category::BLOCKSET)
            {
                sel.name = m_browser->GetItemText(node).ToStdString();
                return sel;
            }
            break;
        case TreeNodeData::Node::ROOM:
            if (sel.category == AssetSelection::Category::ROOM)
            {
                sel.id = static_cast<int>(data->GetValue());
                return sel;
            }
            break;
        case TreeNodeData::Node::SPRITE:
            if (sel.category == AssetSelection::Category::SPRITE)
            {
                sel.id = static_cast<int>(data->GetValue());
                return sel;
            }
            break;
        default:
            break;
        }
    }
    return sel;
}

void MainFrame::OnBrowserSelectionChanged(wxTreeEvent& event)
{
    UpdateAssetButtons();
    event.Skip();
}

void MainFrame::UpdateAssetButtons()
{
    if (m_asset_add == nullptr)
    {
        return;
    }
    const auto sel = GetAssetSelection();
    const bool has_category = sel.category != AssetSelection::Category::NONE;
    const bool has_element = !sel.name.empty() || (sel.id >= 0);
    m_asset_add->Enable(has_category);
    m_asset_remove->Enable(has_element);
    m_asset_manager->Enable(has_category);
}

void MainFrame::ShowAssetManagerForSelection(AssetAction action)
{
    const auto sel = GetAssetSelection();
    if (!m_g || (sel.category == AssetSelection::Category::NONE))
    {
        return;
    }
    if ((action == AssetAction::REMOVE) && sel.name.empty() && (sel.id < 0))
    {
        // Nothing highlighted to delete.
        return;
    }
    switch (sel.category)
    {
    case AssetSelection::Category::TILESET:
        ShowTilesetAssetManager(sel, action);
        break;
    case AssetSelection::Category::BLOCKSET:
        ShowBlocksetAssetManager(sel, action);
        break;
    case AssetSelection::Category::ROOM:
        ShowRoomAssetManager(sel, action);
        break;
    case AssetSelection::Category::SPRITE:
        ShowSpriteAssetManager(sel, action);
        break;
    default:
        break;
    }
    UpdateAssetButtons();
}

void MainFrame::ShowTilesetAssetManager(const AssetSelection& sel, AssetAction action)
{
    TilesetManagerDialog dlg(this, m_g, sel.name,
        action == AssetAction::ADD ? TilesetManagerDialog::InitialAction::ADD
        : action == AssetAction::REMOVE ? TilesetManagerDialog::InitialAction::REMOVE
        : TilesetManagerDialog::InitialAction::NONE);
    dlg.ShowModal();

    const auto to_open = dlg.GetTilesetToOpen();
    if (!dlg.HasChanges() && to_open.empty())
    {
        return;
    }
    // Land on the double-clicked (or freshly added) entry if there is one, else whatever
    // was highlighted. A rename or delete can leave that name meaningless, so fall back to
    // the first tileset.
    const auto room_data = m_g->GetRoomData();
    std::string target = to_open.empty() ? sel.name : to_open;
    bool animated = to_open.empty()
        ? (!target.empty() && room_data->GetAnimatedTileset(target) != nullptr)
        : dlg.IsTilesetToOpenAnimated();
    if (target.empty() ||
        (animated ? room_data->GetAnimatedTileset(target) == nullptr
                  : room_data->GetAllTilesets().count(target) == 0))
    {
        const auto tilesets = room_data->GetTilesets();
        target = tilesets.empty() ? std::string() : tilesets.front()->GetName();
        animated = false;
    }

    std::wstring path;
    if (!target.empty())
    {
        const std::wstring name(target.cbegin(), target.cend());
        if (animated)
        {
            // Animations are nested under the tileset they belong to.
            const auto anim = room_data->GetAnimatedTileset(target);
            const auto parent = anim
                ? room_data->GetTileset(static_cast<uint8_t>(anim->GetIndex().first))
                : nullptr;
            if (parent)
            {
                const auto parent_name = parent->GetName();
                path = L"Tilesets/" + std::wstring(parent_name.cbegin(), parent_name.cend()) + L"/" + name;
            }
        }
        else
        {
            path = L"Tilesets/" + name;
        }
    }

    if (!dlg.HasChanges())
    {
        GoToNavItem(path);
        return;
    }
    wxCommandEvent evt(EVT_REBUILD_NAV_TREE);
    evt.SetInt(-1);
    evt.SetString(wxString(path));
    OnRebuildNavTree(evt);
}

void MainFrame::ShowBlocksetAssetManager(const AssetSelection& sel, AssetAction action)
{
    BlocksetManagerDialog dlg(this, m_g, sel.name,
        action == AssetAction::ADD ? BlocksetManagerDialog::InitialAction::ADD
        : action == AssetAction::REMOVE ? BlocksetManagerDialog::InitialAction::REMOVE
        : BlocksetManagerDialog::InitialAction::NONE);
    dlg.ShowModal();

    const auto to_open = dlg.GetBlocksetToOpen();
    if (!dlg.HasChanges() && to_open.empty())
    {
        return;
    }
    // Land on the double-clicked (or freshly added) entry if there is one, else whatever
    // was highlighted; fall back to the first blockset if that name no longer exists.
    const auto room_data = m_g->GetRoomData();
    std::string target = to_open.empty() ? sel.name : to_open;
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
        GoToNavItem(path);
        return;
    }
    wxCommandEvent evt(EVT_REBUILD_NAV_TREE);
    evt.SetInt(-1);
    evt.SetString(wxString(path));
    OnRebuildNavTree(evt);
}

void MainFrame::ShowRoomAssetManager(const AssetSelection& sel, AssetAction action)
{
    RoomManagerDialog dlg(this, m_g, sel.id >= 0 ? static_cast<uint16_t>(sel.id) : 0,
        action == AssetAction::ADD ? RoomManagerDialog::InitialAction::ADD
        : action == AssetAction::REMOVE ? RoomManagerDialog::InitialAction::REMOVE
        : RoomManagerDialog::InitialAction::NONE);
    dlg.ShowModal();

    const int to_open = dlg.GetRoomToOpen();
    if (!dlg.HasChanges())
    {
        if (to_open >= 0 && to_open < static_cast<int>(m_g->GetRoomData()->GetRoomCount()))
        {
            GoToNavItem(std::wstring(L"Rooms/") +
                m_g->GetRoomData()->GetRoomDisplayName(static_cast<uint16_t>(to_open)), to_open);
        }
        return;
    }
    // Deleting room 5 renumbers every room above it, so the tree is rebuilt. Land on the
    // double-clicked (or freshly added) room, else the highlighted one, clamped in case it
    // was the room that just went.
    const auto room_count = static_cast<int>(m_g->GetRoomData()->GetRoomCount());
    int room = to_open >= 0 ? to_open : std::max(sel.id, 0);
    room = room_count == 0 ? -1 : std::min(room, room_count - 1);
    wxCommandEvent evt(EVT_REBUILD_NAV_TREE);
    evt.SetInt(room);
    OnRebuildNavTree(evt);
}

void MainFrame::ShowSpriteAssetManager(const AssetSelection& sel, AssetAction action)
{
    SpriteManagerDialog dlg(this, m_g, sel.id >= 0 ? sel.id : 0,
        action == AssetAction::ADD ? SpriteManagerDialog::InitialAction::ADD
        : action == AssetAction::REMOVE ? SpriteManagerDialog::InitialAction::REMOVE
        : SpriteManagerDialog::InitialAction::NONE);
    dlg.ShowModal();

    const int to_open = dlg.GetSpriteToOpen();
    if (!dlg.HasChanges() && to_open < 0)
    {
        return;
    }
    // Land on the double-clicked (or freshly added) sprite, else the highlighted one; a
    // rename or delete can leave that id meaningless, so fall back to the first sprite.
    const auto sprite_data = m_g->GetSpriteData();
    int target = to_open >= 0 ? to_open : sel.id;
    if (target < 0 || !sprite_data->IsSprite(static_cast<uint8_t>(target)))
    {
        target = sprite_data->IsSprite(0) ? 0 : -1;
    }
    std::wstring path;
    if (target >= 0)
    {
        path = L"Sprites/" + Landstalker::SpriteData::GetSpriteDisplayName(static_cast<uint8_t>(target));
    }

    if (!dlg.HasChanges())
    {
        GoToNavItem(path, target);
        return;
    }
    wxCommandEvent evt(EVT_REBUILD_NAV_TREE);
    evt.SetInt(target);
    evt.SetString(wxString(path));
    OnRebuildNavTree(evt);
}

std::optional<wxTreeItemId> MainFrame::FindNavItem(const std::wstring& path)
{
    if (path.empty() || !m_browser->GetRootItem().IsOk())
        return std::nullopt;
    std::wistringstream ss(path);
    wxTreeItemIdValue cookie;
    std::wstring name;
    auto c = m_browser->GetRootItem();
    while (std::getline(ss, name, L'/'))
    {
        if (!c.IsOk())
        {
            return std::nullopt;
        }
        c = m_browser->GetFirstChild(c, cookie);
        while (c.IsOk() == true)
        {
            auto label = m_browser->GetItemText(c);
            if (label == name)
            {
                break;
            }
            c = m_browser->GetNextSibling(c);
        }
    }
    if (ss.eof() && c.IsOk())
    {
        return c;
    }
    return std::nullopt;
}

std::optional<wxTreeItemId> MainFrame::InsertNavItem(const std::wstring& path, int img, const TreeNodeData::Node& type, int value, bool no_delete)
{
    static const int CLOSED_FOLDER_ICON = m_imgs->GetIdx("closed_folder");
    static const int OPEN_FOLDER_ICON = m_imgs->GetIdx("open_folder");

    if (path.empty() || !m_browser->GetRootItem().IsOk())
        return std::nullopt;
    std::wistringstream ss(path);
    wxTreeItemIdValue cookie;
    std::wstring name;
    auto parent = m_browser->GetRootItem();
    auto child = parent;
    if (auto existing = FindNavItem(path))
    {
        return existing;
    }
    while (std::getline(ss, name, L'/'))
    {
        child = m_browser->GetFirstChild(parent, cookie);
        while (child.IsOk() == true)
        {
            auto label = m_browser->GetItemText(child);
            if (label == name)
            {
                parent = child;
                break;
            }
            child = m_browser->GetNextSibling(child);
        }
        if (parent.IsOk() && !child.IsOk())
        {
            // Child not found, create one
            if (ss.eof())
            {
                // Final Node
                child = m_browser->AppendItem(parent, name, img, img, new TreeNodeData(type, value, img, no_delete));
            }
            else
            {
                // Subdirectory
                child = m_browser->AppendItem(parent, name, CLOSED_FOLDER_ICON, CLOSED_FOLDER_ICON,
                    new TreeNodeData(TreeNodeData::Node::BASE, value, CLOSED_FOLDER_ICON, no_delete));
                m_browser->SetItemImage(child, OPEN_FOLDER_ICON, wxTreeItemIcon_Expanded);
                m_browser->SetItemImage(child, OPEN_FOLDER_ICON, wxTreeItemIcon_SelectedExpanded);
            }
            parent = child;
        }
    }
    if (ss.eof() && child.IsOk())
    {
        return child;
    }
    return std::nullopt;
}

void MainFrame::SortNavItems(const wxTreeItemId& parent)
{
    if (m_browser->HasChildren(parent))
    {
        wxTreeItemIdValue cookie;
        
        m_browser->SortChildren(parent);
        auto child = m_browser->GetFirstChild(parent, cookie);
        do
        {
            if (m_browser->HasChildren(child))
            {
                SortNavItems(child);
            }
        } while ((child = m_browser->GetNextChild(parent, cookie)));
    }
}

bool MainFrame::RemoveNavItem(const std::wstring& path)
{
    const auto item = FindNavItem(path);
    if (!item || m_browser->HasChildren(*item))
    {
        return false;
    }

    auto* node_data = static_cast<TreeNodeData*>(m_browser->GetItemData(*item));
    if (!node_data || node_data->DoNotDelete())
    {
        return false;
    }

    auto parent = m_browser->GetItemParent(*item);
    m_browser->Delete(*item);

    const auto root = m_browser->GetRootItem();
    while (parent.IsOk() && parent != root && !m_browser->HasChildren(parent))
    {
        node_data = static_cast<TreeNodeData*>(m_browser->GetItemData(parent));
        if (!node_data || node_data->DoNotDelete())
        {
            break;
        }
        const auto next_parent = m_browser->GetItemParent(parent);
        m_browser->Delete(parent);
        parent = next_parent;
    }
    return true;
}

bool MainFrame::RenameNavItem(const std::wstring& old_path, const std::wstring& new_path)
{
    auto old_item = FindNavItem(old_path);
    auto new_item = FindNavItem(new_path);
    if (!old_item || new_item)
    {
        return false;
    }
    if (GetNavItemParent(old_path) == GetNavItemParent(new_path))
    {
        m_browser->SetItemText(*old_item, new_path.substr(new_path.find_last_of(L"/") + 1));
        m_browser->SortChildren(m_browser->GetItemParent(*old_item));
        RevealNavItem(*old_item);
        return true;
    }
    TreeNodeData* node_data = static_cast<TreeNodeData*>(m_browser->GetItemData(*old_item));
    if (!node_data)
    {
        return false;
    }
    new_item = InsertNavItem(new_path, node_data->GetNodeImage(), node_data->GetNodeType(), node_data->GetValue(), node_data->DoNotDelete());
    if (!new_item)
    {
        return false;
    }
    if (!RemoveNavItem(old_path))
    {
        RemoveNavItem(new_path);
        return false;
    }
    SortNavItems(m_browser->GetRootItem());
    RevealNavItem(*new_item);
    return true;
}

bool MainFrame::AddNavItem(const std::wstring& path, int image, const TreeNodeData::Node& type, int value, bool no_delete)
{
    auto item = InsertNavItem(path, image, type, value, no_delete);
    if (item)
    {
        RevealNavItem(*item);
        ProcessSelectedBrowserItem(*item);
    }
    return item.has_value();
}

bool MainFrame::DeleteNavItem(const std::wstring& path)
{
    const auto item = FindNavItem(path);
    if (!item)
        return false;
    // A sibling survives pruning empty ancestors. Never select an invalid last row.
    wxTreeItemId next;
    if (*item == m_browser->GetSelection())
    {
        next = m_browser->GetNextSibling(*item);
        if (!next.IsOk())
            next = m_browser->GetPrevSibling(*item);
    }
    if (!RemoveNavItem(path))
        return false;
    if (next.IsOk())
        m_browser->SelectItem(next);
    UpdateAssetButtons();
    return true;
}

std::wstring MainFrame::GetNavItemParent(const std::wstring& path)
{
    const auto slash = path.find_last_of(L'/');
    return slash == std::wstring::npos ? std::wstring() : path.substr(0, slash);
}

std::optional<wxTreeItemId> MainFrame::ResolveNavItem(const std::wstring& path)
{
    auto item = FindNavItem(path);
    if (!item)
    {
        // Room display names contain '/', which FindNavItem treats as a path separator, so a
        // room leaf - a direct child of "Rooms" labelled with its full name - never resolves by
        // walking. Match the remainder after "Rooms/" against the leaf labels whole instead.
        const std::wstring prefix = L"Rooms/";
        if (path.compare(0, prefix.size(), prefix) == 0)
        {
            const auto rooms_node = FindNavItem(L"Rooms");
            if (rooms_node)
            {
                const std::wstring label = path.substr(prefix.size());
                wxTreeItemIdValue cookie;
                auto child = m_browser->GetFirstChild(*rooms_node, cookie);
                while (child.IsOk())
                {
                    if (m_browser->GetItemText(child).ToStdWstring() == label)
                    {
                        item = child;
                        break;
                    }
                    child = m_browser->GetNextSibling(child);
                }
            }
        }
    }
    return item;
}

void MainFrame::GoToNavItem(const std::wstring& path, int data)
{
    const auto item = ResolveNavItem(path);
    if (item)
    {
        RevealNavItem(*item);
        ProcessSelectedBrowserItem(*item, data);
    }
}

std::wstring MainFrame::GetNavItemPath(const wxTreeItemId& item)
{
    std::vector<std::wstring> parts;
    const auto root = m_browser->GetRootItem();
    for (auto node = item; node.IsOk() && node != root; node = m_browser->GetItemParent(node))
    {
        parts.push_back(m_browser->GetItemText(node).ToStdWstring());
    }
    std::wstring path;
    for (auto it = parts.rbegin(); it != parts.rend(); ++it)
    {
        if (!path.empty())
        {
            path += L'/';
        }
        path += *it;
    }
    return path;
}

void MainFrame::OnRecordNavLocation(wxCommandEvent& event)
{
    if (m_g && !m_nav_navigating)
    {
        PushNavHistory({ event.GetString().ToStdWstring(), event.GetInt() });
    }
}

void MainFrame::PushNavHistory(const NavLocation& loc)
{
    if (loc.path.empty())
    {
        return;
    }
    const bool have_current = m_nav_pos >= 0 && m_nav_pos < static_cast<int>(m_nav_history.size());
    if (have_current)
    {
        // Exact repeat of where we are: nothing to record.
        if (m_nav_history[m_nav_pos] == loc)
        {
            return;
        }
        // The bare open of a sub-navigating editor (sub -1) is immediately refined by the editor
        // reporting its actual element, so replace rather than leave a redundant entry behind.
        if (m_nav_history[m_nav_pos].path == loc.path && m_nav_history[m_nav_pos].sub == -1)
        {
            m_nav_history[m_nav_pos] = loc;
            UpdateNavButtons();
            return;
        }
    }
    // A new visit truncates any forward history, then appends.
    if (m_nav_pos + 1 < static_cast<int>(m_nav_history.size()))
    {
        m_nav_history.erase(m_nav_history.begin() + (m_nav_pos + 1), m_nav_history.end());
    }
    m_nav_history.push_back(loc);
    m_nav_pos = static_cast<int>(m_nav_history.size()) - 1;

    const std::size_t CAP = 100;
    while (m_nav_history.size() > CAP)
    {
        m_nav_history.erase(m_nav_history.begin());
        --m_nav_pos;
    }
    UpdateNavButtons();
}

void MainFrame::NavigateHistory(int pos)
{
    if (pos < 0 || pos >= static_cast<int>(m_nav_history.size()) || pos == m_nav_pos)
    {
        return;
    }
    // Replay the visit without recording it as a new one. The editor may report its restored
    // element back asynchronously, so keep the guard up until that event has been processed.
    m_nav_navigating = true;
    m_nav_pos = pos;
    GoToNavItem(m_nav_history[pos].path, m_nav_history[pos].sub);
    CallAfter([this] { m_nav_navigating = false; });
    UpdateNavButtons();
}

void MainFrame::UpdateNavButtons()
{
    if (m_nav_back)
    {
        m_nav_back->Enable(m_nav_pos > 0);
    }
    if (m_nav_fwd)
    {
        m_nav_fwd->Enable(m_nav_pos >= 0 && m_nav_pos + 1 < static_cast<int>(m_nav_history.size()));
    }
}

void MainFrame::ShowEditor(EditorType editor)
{
    // Editor swapping only touches children of the editor host panel.
    if (!m_editors.at(editor)->IsShown())
    {
        wxWindowUpdateLocker lock(m_mainwin);
        m_activeEditor = m_editors.at(editor);
        for (const auto& ed : m_editors)
        {
            if (ed.second != m_activeEditor)
            {
                ed.second->Hide();
            }
        }
        m_activeEditor->Show();
        this->m_mainwin->GetSizer()->Clear();
        this->m_mainwin->GetSizer()->Add(m_activeEditor, 1, wxALL | wxEXPAND);
        this->m_mainwin->GetSizer()->Layout();
    }
}

void MainFrame::HideAllEditors()
{
    m_activeEditor = nullptr;
    for (const auto& editor : m_editors)
    {
        editor.second->Hide();
    }
}

MainFrame::ReturnCode MainFrame::CloseFiles(bool force)
{
    if (!force && CheckForFileChanges())
    {
        int answer = wxMessageBox("Do you want to save your changes?", "Message", wxYES_NO | wxCANCEL | wxICON_QUESTION);
        if (answer == wxCANCEL)
        {
            return ReturnCode::CANCELLED;
        }
        else if (answer == wxYES)
        {
            auto result = Save();
            if (result != ReturnCode::OK)
            {
                return result;
            }
        }
    }
    wxWindowUpdateLocker lock(this);
    m_activeEditor = nullptr;
    m_statusEditor = nullptr;
    for (const auto& editor : m_editors)
    {
        editor.second->Hide();
        editor.second->ClearGameData();
        editor.second->ClearMenu(*m_menubar);
        editor.second->ClearStatusBar(*m_statusbar);
        editor.second->ClearProperties(*m_properties);
    }
    m_browser->DeleteAllItems();
    m_properties->GetGrid()->Clear();
    m_assets.reset();
    m_g.reset();
    // The visited-item history belongs to the file being closed.
    m_nav_history.clear();
    m_nav_pos = -1;
    m_nav_navigating = false;
    UpdateNavButtons();
    SetMode(Mode::NONE);
    this->SetLabel("Landstalker Editor");
    m_mnu_save_as_asm->Enable(false);
    m_mnu_save_assets->Enable(false);
    m_mnu_save_to_rom->Enable(false);
    m_mnu_save->Enable(false);
    m_mnu_build_asm->Enable(false);
    m_mnu_run_emu->Enable(false);
    m_last.clear();
    m_last_asm.clear();
    m_rom = Landstalker::Rom();
    m_asmfile = false;
    m_last_was_asm = false;
    UpdateAssetButtons();
    m_built_rom.clear();
    return ReturnCode::OK;
}

bool MainFrame::CheckForFileChanges()
{
    if (m_g)
    {
        for (const auto& editor : m_editors)
        {
            editor.second->CommitPendingEdits();
        }
    }
    if (m_assets)
    {
        try
        {
            wxBusyCursor cursor;
            return m_assets->Modified(Landstalker::AssetExport(m_g, m_asmfile ? nullptr : &m_rom));
        }
        catch (const std::exception&)
        {
            // An unrepresentable edit must still trigger the save prompt.
            return true;
        }
    }
    if (m_g && m_g->HasBeenModified())
    {
        // Name the datasets that report changes. A "do you want to save?" prompt the user
        // did not expect is otherwise very hard to attribute, since HasBeenModified() only
        // reports a single bool for the whole project.
        const std::pair<const char*, bool> datasets[] = {
            { "rooms",    m_g->GetRoomData()->HasBeenModified() },
            { "graphics", m_g->GetGraphicsData()->HasBeenModified() },
            { "strings",  m_g->GetStringData()->HasBeenModified() },
            { "sprites",  m_g->GetSpriteData()->HasBeenModified() },
            { "script",   m_g->GetScriptData()->HasBeenModified() },
            { "audio",    m_g->GetAudioData()->HasBeenModified() },
            { "music",    m_g->GetMusicData()->HasBeenModified() },
        };
        std::string modified;
        for (const auto& dataset : datasets)
        {
            if (dataset.second)
            {
                modified += modified.empty() ? "" : ", ";
                modified += dataset.first;
            }
        }
        Landstalker::Debug("Unsaved changes reported by: " + (modified.empty() ? "<none>" : modified));
        return true;
    }
    return false;
}

static Landstalker::AssetImport::Files ReadAssetZip(const wxString& path)
{
    wxFileInputStream input(path);
    if (!input.IsOk()) throw std::runtime_error("Could not read the ZIP file.");
    wxZipInputStream zip(input);
    // Bound both directory size and actual decompressed bytes. No entry is
    // extracted to disk, including files the editor does not interpret.
    const int count = zip.GetTotalEntries();
    if (count < 1 || count > 65535) throw std::runtime_error("Invalid or oversized ZIP directory.");
    Landstalker::AssetImport::Files files;
    std::set<wxString> names;
    std::size_t remaining = 256 * 1024 * 1024;
    for (int i = 0; i < count; ++i)
    {
        std::unique_ptr<wxZipEntry> entry(zip.GetNextEntry());
        if (!entry) throw std::runtime_error("Incomplete ZIP directory.");
        if (entry->IsDir()) continue;
        const auto name = entry->GetInternalName();
        if (name.empty() || name.size() > 1024 || name.StartsWith("/") || name.Contains("\\") ||
            name.Contains(":") || name.Contains("//") || ("/" + name + "/").Contains("/../") ||
            ("/" + name + "/").Contains("/./") || !names.insert(name.Lower()).second)
            throw std::runtime_error("Invalid or duplicate ZIP entry: " + name.ToStdString());
        if (entry->GetFlags() & wxZIP_ENCRYPTED)
            throw std::runtime_error("Encrypted ZIP entries are unsupported.");
        const auto size = entry->GetSize();
        if (size < 0 || size > 64 * 1024 * 1024 || static_cast<std::size_t>(size) > remaining)
            throw std::runtime_error("Assets ZIP exceeds the import size limit.");
        auto& data = files[name.ToStdString(wxConvUTF8)];
        data.resize(static_cast<std::size_t>(size));
        remaining -= data.size();
        // miniz can store small files with a zero local size and a trailing
        // descriptor. wxZipInputStream uses that zero as the stored length.
        // OpenEntry positions the seekable input just after the local header.
        if (entry->GetMethod() == wxZIP_METHOD_STORE && (entry->GetFlags() & wxZIP_SUMS_FOLLOW))
        {
            const auto crc = entry->GetCrc();
            if (entry->GetCompressedSize() != size || !zip.OpenEntry(*entry) ||
                (size && input.Read(data.data(), data.size()).LastRead() != data.size()) ||
                crc32(0, data.data(), static_cast<uInt>(data.size())) != crc || !zip.CloseEntry())
                throw std::runtime_error("Corrupt stored ZIP entry: " + name.ToStdString());
            continue;
        }
        if (size && zip.Read(data.data(), data.size()).LastRead() != data.size())
            throw std::runtime_error("Incomplete ZIP entry: " + name.ToStdString());
        // Read to EOF even for empty members to check the CRC and actual size.
        char extra;
        if (zip.Read(&extra, 1).LastRead() || !zip.Eof() || !zip.CloseEntry())
            throw std::runtime_error("Corrupt ZIP entry: " + name.ToStdString());
    }
    return files;
}

void MainFrame::OpenAssets(const wxString& path, wxString base)
{
    bool closed = false;
    try
    {
        auto project = std::make_unique<Landstalker::AssetImport>(ReadAssetZip(path));
        if (base.empty())
        {
            const wxString region = wxString::FromUTF8(project->Region());
            wxFileDialog pick(this, _("Select matching base ROM or assembly") +
                (region.empty() ? wxString() : " (" + region + ")"),
                m_config->Read("/assets/base_directory", wxEmptyString), "",
                _("Base ROM or assembly (*.bin; *.md; *.sgd; *.asm)|*.bin;*.md;*.sgd;*.asm|All files (*.*)|*.*"),
                wxFD_OPEN | wxFD_FILE_MUST_EXIST);
            if (pick.ShowModal() != wxID_OK) return;
            base = pick.GetPath();
        }
        const bool assembly = wxFileName(base).GetExt().CmpNoCase("asm") == 0;
        if (!assembly)
        {
            using Offsets = Landstalker::RomOffsets;
            wxFileInputStream rom(base);
            std::string date(Offsets::BUILD_DATE_LENGTH, 0);
            if (!rom.IsOk() || rom.GetLength() != Offsets::EXPECTED_SIZE ||
                rom.SeekI(Offsets::BUILD_DATE_BEGIN) == wxInvalidOffset ||
                rom.Read(date.data(), date.size()).LastRead() != date.size() ||
                !Offsets::GetRegionFromReleaseDate(date))
                throw std::runtime_error("Select a standard Landstalker ROM or the main assembly file.");
            auto region = Offsets::GetRegionName(*Offsets::GetRegionFromReleaseDate(date));
            if (!project->Region().empty() && region != project->Region())
                throw std::runtime_error("The ROM does not match the archive region.");
        }
        if (CloseFiles() != ReturnCode::OK) return;
        closed = true;
        if (assembly)
        {
            AssemblyBuilderDialog::SetProjectRegionFromAsm(base);
            if (!AssemblyBuilderDialog::PrepareAssemblyAssets(this, base)) return;
        }
        OpenLabelsFile((assembly ? wxFileName(base).GetPath() : base).ToStdString());
        auto game = std::make_shared<Landstalker::GameData>();
        {
            wxProgressDialog dialog(_("Opening Assets ZIP"), _("Loading base project..."), 100, this);
            auto work = std::async(std::launch::async, [&, source = base.ToStdString()] {
                if (assembly)
                    game->Open(std::filesystem::path(source));
                else
                {
                    m_rom.load_from_file(source);
                    game->Open(m_rom);
                }
                project->Apply(game, assembly ? nullptr : &m_rom);
            });
            while (work.wait_for(std::chrono::milliseconds(100)) != std::future_status::ready)
                dialog.Pulse(_("Loading base project and applying assets..."));
            work.get();
        }
        m_config->Write("/assets/base_directory", wxFileName(base).GetPath());
        m_g = std::move(game);
        m_assets = std::move(project);
        m_asmfile = assembly;
        m_last = path;
        SetLabel("Landstalker Editor - " + path);
        InitUI();
        m_filehistory->AddFileToHistory(path);
        if (!m_assets->Preserved().empty())
        {
            wxString details;
            unsigned shown = 0;
            for (const auto& file : m_assets->Preserved())
            {
                if (++shown > 10) { details += "\n..."; break; }
                details += "\n" + wxString::FromUTF8(file);
            }
            wxMessageBox(_("These archive changes are preserved in the ZIP but unavailable in the native editors. "
                           "The editors show base data for those files.\n") + details,
                         _("Archive-only assets"), wxOK | wxICON_INFORMATION, this);
        }
    }
    catch (const std::exception& e)
    {
        if (closed) CloseFiles(true);
        wxMessageBox(wxString::FromUTF8(e.what()), _("Unable to open assets ZIP"), wxOK | wxICON_ERROR, this);
    }
}

void MainFrame::OpenFile(const wxString& path)
{
    if (!wxFileExists(path))
    {
        wxMessageBox("File not found: " + path, "Open project", wxOK | wxICON_ERROR, this);
        return;
    }
    auto path_obj = std::filesystem::path(path.ToStdString());
    auto extension = path_obj.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
        [](const unsigned char i) { return std::tolower(i); });
    if (extension == ".zip")
    {
        OpenAssets(path);
    }
    else if (extension == ".asm")
    {
        OpenAsmFile(path);
    }
    else
    {
        OpenRomFile(path);
    }
}

void MainFrame::OpenLabelsFile(std::string path)
{
    std::filesystem::path path_obj = std::filesystem::path(path);
    if (std::filesystem::is_directory(path_obj))
    {
        path_obj /= "landstalker_labels.yaml";
    }
    else
    {
        std::string prefix = path_obj.has_stem() ? path_obj.stem().string() : "landstalker";
        path_obj = path_obj.replace_filename(prefix + "_labels.yaml");
    }
    Landstalker::Labels::LoadData(path_obj.string());
}

void MainFrame::OnOpen(wxCommandEvent& event)
{
    wxFileDialog fdlog(this, "Open file", "", "",
        "All compatible files (*.bin; *.md; landstalker*.asm; *.zip)|landstalker*.asm;*.bin;*.md;*.zip|"
        "Landstalker assets ZIP (*.zip)|*.zip|"
        "ROM files (*.bin; *.md)|*.bin;*.md|"
        "Top-level assembler file (landstalker*.asm)|landstalker*.asm|"
        "All files (*.*)|*.*",
        wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (fdlog.ShowModal() == wxID_OK)
    {
        OpenFile(fdlog.GetPath());
    }
    event.Skip();
}

void MainFrame::OnSaveAssets(wxCommandEvent&)
{
    if (!m_g)
        return;
    wxFileDialog dialog(this, _("Save Assets ZIP"), "", "landstalker_assets.zip",
        _("Assets archives (*.zip)|*.zip"), wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if (dialog.ShowModal() != wxID_OK)
        return;

    wxFileName file(dialog.GetPath());
    if (!file.HasExt())
    {
        file.SetExt("zip");
        if (file.FileExists() && wxMessageBox(file.GetFullPath() + _(" already exists. Replace it?"),
            _("Save Assets ZIP"), wxYES_NO | wxNO_DEFAULT | wxICON_WARNING, this) != wxYES)
            return;
    }
    if (file.GetExt().CmpNoCase("zip") != 0)
    {
        wxMessageBox(_("Choose a file with the .zip extension."), _("Save Assets ZIP"), wxOK | wxICON_ERROR, this);
        return;
    }
    try
    {
        SaveAssets(file.GetFullPath());
    }
    catch (const std::exception& e)
    {
        wxMessageBox(wxString::FromUTF8(e.what()), _("Unable to save assets ZIP"), wxOK | wxICON_ERROR, this);
    }
}

bool MainFrame::SaveAssets(const wxString& path)
{
    for (const auto& editor : m_editors)
        editor.second->CommitPendingEdits();

    wxProgressDialog progress(_("Save Assets ZIP"), _("Exporting project assets..."), 100, this,
        wxPD_APP_MODAL | wxPD_CAN_ABORT | wxPD_AUTO_HIDE);
    wxStopWatch elapsed;
    wxTempFileOutputStream file(path);
    if (!file.IsOk())
        throw std::runtime_error("Could not open the output file.");
    Landstalker::AssetImport::Files snapshot;
    struct Cancelled {};
    try
    {
        wxZipOutputStream zip(file);
        const wxDateTime timestamp(1, wxDateTime::Jan, 1980);
        const Landstalker::AssetExport current(m_g, m_asmfile ? nullptr : &m_rom);
        auto write = [&](const std::string& name, const std::vector<uint8_t>& data) {
            if (elapsed.Time() >= 100)
            {
                if (!progress.Pulse())
                    throw Cancelled{};
                elapsed.Start();
            }
            if (!zip.PutNextEntry(wxString::FromUTF8(name), timestamp, data.size()) ||
                (!data.empty() && zip.Write(data.data(), data.size()).LastWrite() != data.size()) ||
                !zip.CloseEntry())
                throw std::runtime_error("Could not write " + name);
        };
        if (m_assets)
        {
            snapshot = m_assets->Capture(current);
            m_assets->Write(snapshot, write);
        }
        else
            current.Export(write);
        if (!zip.Close())
            throw std::runtime_error("Could not finish the ZIP archive.");
    }
    catch (const Cancelled&)
    {
        return false; // The temporary stream discards the incomplete archive.
    }
    if (!file.Commit())
        throw std::runtime_error("Could not replace the output file.");
    if (m_assets)
    {
        m_assets->Saved(std::move(snapshot));
        m_last = path;
        SetLabel("Landstalker Editor - " + path);
        m_filehistory->AddFileToHistory(path);
    }
    return true;
}

void MainFrame::OnSaveAsAsm(wxCommandEvent& event)
{
    try
    {
        auto result = SaveAsAsm();
        if (result == ReturnCode::ERR)
        {
            wxMessageBox("Failed to save as assembler.");
        }
    }
    catch (const std::exception& e)
    {
        wxMessageBox(std::string("Failed to save as assembler: ") + e.what(), "Error", wxICON_ERROR);
    }
    event.Skip();
}

void MainFrame::OnSaveToRom(wxCommandEvent& event)
{
    try
    {
        auto result = SaveToRom();
        if (result == ReturnCode::ERR)
        {
            wxMessageBox("Failed to save to ROM.");
        }
    }
    catch (const std::exception& e)
    {
        wxMessageBox(std::string("Failed to save to ROM: ") + e.what(), "Error", wxICON_ERROR);
    }
    event.Skip();
}

void MainFrame::OnSave(wxCommandEvent& /*event*/)
{
    if (!m_last.empty())
    {
        Save();
    }
}

void MainFrame::OnBuildAsm(wxCommandEvent& /*event*/)
{
    if (m_last_asm.empty())
    {
        return;
    }
    for (const auto& editor : m_editors)
    {
        editor.second->CommitPendingEdits();
    }
    AssemblyBuilderDialog bdlg(this, m_last_asm, m_g, AssemblyBuilderDialog::Func::BUILD);
    bdlg.ShowModal();
    if(bdlg.DidOperationSucceed())
    {
        auto romfile = wxFileName(m_last_asm, "");
        romfile.SetFullName(bdlg.GetBuiltRomName());
        if (romfile.Exists())
        {
            m_built_rom = romfile.GetFullPath();
            m_mnu_run_emu->Enable(true);
        }
    }
}

void MainFrame::OnRunEmulator(wxCommandEvent& /*event*/)
{
    if (m_built_rom.empty())
    {
        return;
    }
    AssemblyBuilderDialog bdlg(this, m_built_rom, m_g, AssemblyBuilderDialog::Func::RUN);
    bdlg.ShowModal();
}

void MainFrame::OnBuildOptions(wxCommandEvent& /*event*/)
{
    BuildOptionsDialog dlg(this, m_config);
    dlg.ShowModal();
}

void MainFrame::OnPreferences(wxCommandEvent& /*event*/)
{
    ApplicationPreferencesDialog dlg(this, m_config);
    if (dlg.ShowModal() == wxID_OK)
    {
        GetRoomEditor()->SetDirectionInputMode(dlg.GetDirectionInputMode());
    }
}

void MainFrame::RevealNavItem(const wxTreeItemId& item)
{
    std::vector<wxTreeItemId> ancestors;
    const auto root = m_browser->GetRootItem();
    for (auto parent = m_browser->GetItemParent(item); parent.IsOk(); parent = m_browser->GetItemParent(parent))
    {
        if (parent == root && m_browser->HasFlag(wxTR_HIDE_ROOT))
        {
            break;
        }
        ancestors.push_back(parent);
    }
    for (auto it = ancestors.rbegin(); it != ancestors.rend(); ++it)
    {
        m_browser->Expand(*it);
    }
    m_browser->SelectItem(item);
    m_browser->EnsureVisible(item);
}

void MainFrame::OnMRUFile(wxCommandEvent& event)
{
    const auto index = static_cast<size_t>(event.GetId() - wxID_FILE1);
    if (index < m_filehistory->GetCount())
    {
        const wxString path = m_filehistory->GetHistoryFile(index);
        OpenFile(path);
    }
}

void MainFrame::SetMode(const Mode& mode)
{
    m_mode = mode;
    RefreshEditor();
}

void MainFrame::RefreshEditor()
{
    switch (m_mode)
    {
    case Mode::STRING:
        // Display Strings
        GetStringEditor()->SetMode(static_cast<Landstalker::StringData::Type>(m_seldata));
        ShowEditor(EditorType::STRING);
        break;
    case Mode::TILESET:
        // Display tileset
        GetTilesetEditor()->Open(m_selname);
        ShowEditor(EditorType::TILESET);
        break;
    case Mode::ANIMATED_TILESET:
        // Display animated tileset
        GetTilesetEditor()->OpenAnimated(m_selname);
        ShowEditor(EditorType::TILESET);
        break;
    case Mode::BLOCKSET:
        // Display Blockset
        GetBlocksetEditor()->Open(m_selname);
        ShowEditor(EditorType::BLOCKSET);
        break;
    case Mode::PALETTE:
        // Display palettes
        GetPaletteEditor()->SetMode(static_cast<PaletteListFrame::Mode>(m_seldata));
        ShowEditor(EditorType::PALETTE);
        break;
    case Mode::ROOMMAP:
        // Display room map
        ShowEditor(EditorType::MAP_VIEW);
        GetRoomEditor()->SetRoomNum(m_seldata & 0xFFFF);
        break;
    case Mode::SPRITE:
        // Display sprite
        GetSpriteEditor()->Open(m_seldata & 0xFF);
        ShowEditor(EditorType::SPRITE);
        break;
    case Mode::IMAGE:
        // Display image
        GetMap2DEditor()->Open(m_selname);
        ShowEditor(EditorType::MAP_2D);
        break;
    case Mode::ENTITY:
        // Display entity. When replaying a back/forward location, m_extradata is the entity to
        // restore; a plain click on the "Entities" node passes -1 to keep the current selection.
        GetEntityViewer()->Open(m_nav_navigating ? m_extradata : -1);
        ShowEditor(EditorType::ENTITY);
        break;
    case Mode::BEHAVIOUR_SCRIPT:
        // The "Entity Scripts" node carries -1: keep whichever script the editor already has
        // open (falling back to script 0 on the very first visit). Per-script navigation is the
        // editor's own left-hand list.
        GetBehaviourScriptEditor()->Open(m_seldata >= 0 ? m_seldata
            : std::max(GetBehaviourScriptEditor()->GetOpenScriptId(), 0));
        ShowEditor(EditorType::BEHAVIOUR_SCRIPT);
        break;
    case Mode::SCRIPT:
        // Display script
        GetScriptEditor()->Open(m_extradata);
        ShowEditor(EditorType::SCRIPT);
        break;
    case Mode::SCRIPT_TABLE:
        // Display script table
        GetScriptTableEditor()->Open(static_cast<ScriptTableTreeCategory>(m_seldata >> 16));
        ShowEditor(EditorType::SCRIPT_TABLE);
        break;
    case Mode::PROGRESS_FLAGS:
        // Display flags
        GetProgressFlagsEditorFrame()->Open(m_seldata & 0xFFFF, m_extradata);
        ShowEditor(EditorType::PROGRESS_FLAGS);
        break;
    case Mode::CHARACTER_SFX:
        // Display character SFX
        GetCharacterSfxEditorFrame()->Open(m_extradata);
        ShowEditor(EditorType::CHARACTER_SFX);
        break;
    case Mode::ROOM_CONSTANTS:
        // Display room index constants
        GetRoomConstantsEditorFrame()->Open(m_extradata);
        ShowEditor(EditorType::ROOM_CONSTANTS);
        break;
    case Mode::INVENTORY_LAYOUT:
        // Display the item-menu ordering table
        GetInventoryLayoutEditorFrame()->Open();
        ShowEditor(EditorType::INVENTORY_LAYOUT);
        break;
    case Mode::EQUIP_LAYOUT:
        // Display the equip-menu candidate table
        GetEquipLayoutEditorFrame()->Open();
        ShowEditor(EditorType::EQUIP_LAYOUT);
        break;
    case Mode::INPUT_TABLE:
        // Display the scripted-input playback table
        GetInputTableEditorFrame()->Open();
        ShowEditor(EditorType::INPUT_TABLE);
        break;
    case Mode::FRIDAY_ANIMATION:
        // Display the Friday overlay-animation waypoint tables
        GetFridayAnimationEditorFrame()->Open();
        ShowEditor(EditorType::FRIDAY_ANIMATION);
        break;
    case Mode::DAMAGE_CONSTANTS:
        // Display the sword/armour damage-modifier constants
        GetDamageConstantsEditorFrame()->Open();
        ShowEditor(EditorType::DAMAGE_CONSTANTS);
        break;
    case Mode::AUDIO_SAMPLES:
        // Display the PCM sample bank waveforms/import/export
        GetSampleEditorFrame()->Open();
        ShowEditor(EditorType::AUDIO_SAMPLES);
        break;
    case Mode::MUSIC_TRACK:
    case Mode::SFX_ENTRY:
        GetAudioSequenceEditorFrame()->Open(m_mode == Mode::MUSIC_TRACK
            ? AudioSequenceEditorFrame::Kind::Music : AudioSequenceEditorFrame::Kind::Sfx, m_seldata);
        ShowEditor(EditorType::AUDIO_SEQUENCE);
        break;
    case Mode::AUDIO_BANK_MAPPING:
        // Display the music bank / SFX table slot mapping
        GetAudioBankMappingFrame()->Open();
        ShowEditor(EditorType::AUDIO_BANK_MAPPING);
        break;
    case Mode::YM_INSTRUMENTS:
        // Display the FM (YM2612) instrument patch table
        GetYmInstrumentEditorFrame()->Open();
        ShowEditor(EditorType::YM_INSTRUMENTS);
        break;
    case Mode::INSTRUMENT_PARAMS:
        // Display the driver's PSG envelope / pitch effect / frequency parameter tables
        GetInstrumentParamsFrame()->Open();
        ShowEditor(EditorType::INSTRUMENT_PARAMS);
        break;
    case Mode::CUTSCENE_ACTIONS:
        // Display the cutscene action code (dialogueactions.asm)
        GetCutsceneEditorFrame()->Open();
        ShowEditor(EditorType::CUTSCENE_ACTIONS);
        break;
    case Mode::TRIGGER_ACTIONS:
        // Display the behaviour trigger action code (triggeractions.asm)
        GetTriggerEditorFrame()->Open();
        ShowEditor(EditorType::TRIGGER_ACTIONS);
        break;
    case Mode::ROOM_ACTIONS:
        // Display the per-room fixup chain (customroomactions1/2.asm)
        GetRoomActionsEditorFrame()->Open();
        ShowEditor(EditorType::ROOM_ACTIONS);
        break;
    case Mode::ITEM_USE:
        // Display the item pre-use / post-use handlers
        GetItemUseEditorFrame()->Open();
        ShowEditor(EditorType::ITEM_USE);
        break;
    case Mode::CHARSET:
        // Display character set mappings
        GetCharsetEditor()->Open();
        ShowEditor(EditorType::CHARSET);
        break;
    case Mode::NONE:
    default:
        HideAllEditors();
        break;
    }
}

ImageList& MainFrame::GetImageList()
{
	return *m_imgs;
}

void MainFrame::OnBrowserSelect(wxTreeEvent& event)
{
    ProcessSelectedBrowserItem(event.GetItem());
    event.Skip();
}

void MainFrame::ProcessSelectedBrowserItem(const wxTreeItemId& item, int data)
{
    if (!m_g || !item.IsOk())
        return;
    auto* item_data = static_cast<TreeNodeData*>(m_browser->GetItemData(item));
    if (!item_data || item_data->GetNodeType() == TreeNodeData::Node::BASE)
        return;
    m_selname = m_browser->GetItemText(item);
    m_seldata = item_data->GetValue();
    m_extradata = data;
    switch (item_data->GetNodeType())
    {
    case TreeNodeData::Node::STRING:
        SetMode(Mode::STRING);
        break;
    case TreeNodeData::Node::TILESET:
        SetMode(Mode::TILESET);
        break;
    case TreeNodeData::Node::ANIM_TILESET:
        SetMode(Mode::ANIMATED_TILESET);
        break;
    case TreeNodeData::Node::BLOCKSET:
        SetMode(Mode::BLOCKSET);
        break;
    case TreeNodeData::Node::PALETTE:
        SetMode(Mode::PALETTE);
        break;
    case TreeNodeData::Node::ROOM:
        SetMode(Mode::ROOMMAP);
        break;
    case TreeNodeData::Node::SPRITE:
        SetMode(Mode::SPRITE);
        break;
    case TreeNodeData::Node::IMAGE:
        SetMode(Mode::IMAGE);
        break;
    case TreeNodeData::Node::ENTITY:
        SetMode(Mode::ENTITY);
        break;
    case TreeNodeData::Node::BEHAVIOUR_SCRIPT:
        SetMode(Mode::BEHAVIOUR_SCRIPT);
        break;
    case TreeNodeData::Node::SCRIPT:
        SetMode(Mode::SCRIPT);
        break;
    case TreeNodeData::Node::SCRIPT_TABLE:
        SetMode(Mode::SCRIPT_TABLE);
        break;
    case TreeNodeData::Node::PROGRESS_FLAGS:
        SetMode(Mode::PROGRESS_FLAGS);
        break;
    case TreeNodeData::Node::CHARACTER_SFX:
        SetMode(Mode::CHARACTER_SFX);
        break;
    case TreeNodeData::Node::ROOM_CONSTANTS:
        SetMode(Mode::ROOM_CONSTANTS);
        break;
    case TreeNodeData::Node::INVENTORY_LAYOUT:
        SetMode(Mode::INVENTORY_LAYOUT);
        break;
    case TreeNodeData::Node::EQUIP_LAYOUT:
        SetMode(Mode::EQUIP_LAYOUT);
        break;
    case TreeNodeData::Node::INPUT_TABLE:
        SetMode(Mode::INPUT_TABLE);
        break;
    case TreeNodeData::Node::FRIDAY_ANIMATION:
        SetMode(Mode::FRIDAY_ANIMATION);
        break;
    case TreeNodeData::Node::DAMAGE_CONSTANTS:
        SetMode(Mode::DAMAGE_CONSTANTS);
        break;
    case TreeNodeData::Node::AUDIO_SAMPLES:
        SetMode(Mode::AUDIO_SAMPLES);
        break;
    case TreeNodeData::Node::MUSIC_TRACK:
        SetMode(Mode::MUSIC_TRACK);
        break;
    case TreeNodeData::Node::SFX_ENTRY:
        SetMode(Mode::SFX_ENTRY);
        break;
    case TreeNodeData::Node::YM_INSTRUMENTS:
        SetMode(Mode::YM_INSTRUMENTS);
        break;
    case TreeNodeData::Node::INSTRUMENT_PARAMS:
        SetMode(Mode::INSTRUMENT_PARAMS);
        break;
    case TreeNodeData::Node::AUDIO_BANK_MAPPING:
        SetMode(Mode::AUDIO_BANK_MAPPING);
        break;
    case TreeNodeData::Node::CUTSCENE_ACTIONS:
        SetMode(Mode::CUTSCENE_ACTIONS);
        break;
    case TreeNodeData::Node::TRIGGER_ACTIONS:
        SetMode(Mode::TRIGGER_ACTIONS);
        break;
    case TreeNodeData::Node::ROOM_ACTIONS:
        SetMode(Mode::ROOM_ACTIONS);
        break;
    case TreeNodeData::Node::ITEM_USE:
        SetMode(Mode::ITEM_USE);
        break;
    case TreeNodeData::Node::CHARSET:
        SetMode(Mode::CHARSET);
        break;
    default:
        // do nothing
        break;
    }
    // Record the visit for the back/forward buttons - only real items (folders are BASE), and
    // not while a back/forward move is itself replaying a visit.
    if (!m_nav_navigating)
    {
        PushNavHistory({ GetNavItemPath(item), -1 });
    }
}

TilesetEditorFrame* MainFrame::GetTilesetEditor()
{
    return static_cast<TilesetEditorFrame*>(m_editors.at(EditorType::TILESET));
}

StringEditorFrame* MainFrame::GetStringEditor()
{
    return static_cast<StringEditorFrame*>(m_editors.at(EditorType::STRING));
}

PaletteListFrame* MainFrame::GetPaletteEditor()
{
    return static_cast<PaletteListFrame*>(m_editors.at(EditorType::PALETTE));
}

RoomViewerFrame* MainFrame::GetRoomEditor()
{
    return static_cast<RoomViewerFrame*>(m_editors.at(EditorType::MAP_VIEW));
}

Map2DEditorFrame* MainFrame::GetMap2DEditor()
{
    return static_cast<Map2DEditorFrame*>(m_editors.at(EditorType::MAP_2D));
}

BlocksetEditorFrame* MainFrame::GetBlocksetEditor()
{
    return static_cast<BlocksetEditorFrame*>(m_editors.at(EditorType::BLOCKSET));
}

SpriteEditorFrame* MainFrame::GetSpriteEditor()
{
    return static_cast<SpriteEditorFrame*>(m_editors.at(EditorType::SPRITE));
}

EntityViewerFrame* MainFrame::GetEntityViewer()
{
    return static_cast<EntityViewerFrame*>(m_editors.at(EditorType::ENTITY));
}

BehaviourScriptEditorFrame* MainFrame::GetBehaviourScriptEditor()
{
    return static_cast<BehaviourScriptEditorFrame*>(m_editors.at(EditorType::BEHAVIOUR_SCRIPT));
}

ScriptEditorFrame* MainFrame::GetScriptEditor()
{
    return static_cast<ScriptEditorFrame*>(m_editors.at(EditorType::SCRIPT));
}

ScriptTableTreeEditorFrame* MainFrame::GetScriptTableEditor()
{
    return static_cast<ScriptTableTreeEditorFrame*>(m_editors.at(EditorType::SCRIPT_TABLE));
}

ProgressFlagsEditorFrame* MainFrame::GetProgressFlagsEditorFrame()
{
    return static_cast<ProgressFlagsEditorFrame*>(m_editors.at(EditorType::PROGRESS_FLAGS));
}

CharacterSfxEditorFrame* MainFrame::GetCharacterSfxEditorFrame()
{
    return static_cast<CharacterSfxEditorFrame*>(m_editors.at(EditorType::CHARACTER_SFX));
}

RoomConstantsEditorFrame* MainFrame::GetRoomConstantsEditorFrame()
{
    return static_cast<RoomConstantsEditorFrame*>(m_editors.at(EditorType::ROOM_CONSTANTS));
}

InventoryLayoutFrame* MainFrame::GetInventoryLayoutEditorFrame()
{
    return static_cast<InventoryLayoutFrame*>(m_editors.at(EditorType::INVENTORY_LAYOUT));
}

EquipLayoutFrame* MainFrame::GetEquipLayoutEditorFrame()
{
    return static_cast<EquipLayoutFrame*>(m_editors.at(EditorType::EQUIP_LAYOUT));
}

InputTableFrame* MainFrame::GetInputTableEditorFrame()
{
    return static_cast<InputTableFrame*>(m_editors.at(EditorType::INPUT_TABLE));
}

FridayAnimationFrame* MainFrame::GetFridayAnimationEditorFrame()
{
    return static_cast<FridayAnimationFrame*>(m_editors.at(EditorType::FRIDAY_ANIMATION));
}

DamageConstantsFrame* MainFrame::GetDamageConstantsEditorFrame()
{
    return static_cast<DamageConstantsFrame*>(m_editors.at(EditorType::DAMAGE_CONSTANTS));
}

SampleEditorFrame* MainFrame::GetSampleEditorFrame()
{
    return static_cast<SampleEditorFrame*>(m_editors.at(EditorType::AUDIO_SAMPLES));
}

AudioSequenceEditorFrame* MainFrame::GetAudioSequenceEditorFrame()
{
    return static_cast<AudioSequenceEditorFrame*>(m_editors.at(EditorType::AUDIO_SEQUENCE));
}

AudioBankMappingFrame* MainFrame::GetAudioBankMappingFrame()
{
    return static_cast<AudioBankMappingFrame*>(m_editors.at(EditorType::AUDIO_BANK_MAPPING));
}

YmInstrumentEditorFrame* MainFrame::GetYmInstrumentEditorFrame()
{
    return static_cast<YmInstrumentEditorFrame*>(m_editors.at(EditorType::YM_INSTRUMENTS));
}

InstrumentParamsFrame* MainFrame::GetInstrumentParamsFrame()
{
    return static_cast<InstrumentParamsFrame*>(m_editors.at(EditorType::INSTRUMENT_PARAMS));
}

TriggerEditorFrame* MainFrame::GetTriggerEditorFrame()
{
    return static_cast<TriggerEditorFrame*>(m_editors.at(EditorType::TRIGGER_ACTIONS));
}

RoomActionsEditorFrame* MainFrame::GetRoomActionsEditorFrame()
{
    return static_cast<RoomActionsEditorFrame*>(m_editors.at(EditorType::ROOM_ACTIONS));
}

ItemUseEditorFrame* MainFrame::GetItemUseEditorFrame()
{
    return static_cast<ItemUseEditorFrame*>(m_editors.at(EditorType::ITEM_USE));
}

CutsceneEditorFrame* MainFrame::GetCutsceneEditorFrame()
{
    return static_cast<CutsceneEditorFrame*>(m_editors.at(EditorType::CUTSCENE_ACTIONS));
}

CharsetEditorFrame* MainFrame::GetCharsetEditor()
{
    return static_cast<CharsetEditorFrame*>(m_editors.at(EditorType::CHARSET));
}

void MainFrame::OnClose(wxCloseEvent& event)
{
    if(CloseFiles(!event.CanVeto()) != ReturnCode::OK)
    {
        event.Veto();
        return;
    }
    event.Skip();
}
