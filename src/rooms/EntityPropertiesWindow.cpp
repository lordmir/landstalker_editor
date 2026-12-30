#include <rooms/EntityPropertiesWindow.h>
#include <misc/DataViewModelAssociate.h>

#include <wx/artprov.h>
#include <wx/bmpbuttn.h>
#include <wx/msgdlg.h>
#include <wx/settings.h>
#include <landstalker/misc/Utils.h>
#include <landstalker/main/SpriteData.h>
#include <landstalker/main/GameData.h>
#include <script/ScriptTableTreeEditorDialog.h>
#include <script/ScriptTreeActionEditors.h>
#include <wx/wupdlock.h>
#include <algorithm>
#include <vector>

namespace
{
int SelectionOr(const LookupChoiceControl* combo, int fallback)
{
    const int sel = combo->GetSelection();
    if (sel != wxNOT_FOUND)
    {
        return sel;
    }
    return fallback;
}
}

enum ID
{
    ID_HEADER = 20001,
    ID_TYPE,
    ID_X,
    ID_Y,
    ID_Z,
    ID_ROT,
    ID_PAL,
    ID_SPD,
    ID_BEHAV,
    ID_DLG,
    ID_FH,
    ID_FR,
    ID_FP,
    ID_FD,
    ID_FV,
    ID_FS,
    ID_FG,
    ID_FF,
    ID_FX,
    ID_FT,
    ID_CPYSRC,
    ID_CHEST_PREV,
    ID_CHEST_IDX,
    ID_CHEST_CONTENT,
    ID_BEHAV_NAME_APPLY,
    ID_BEHAV_NAME_CANCEL,
    ID_DLG_MAP_DIALOGUE,
    ID_DLG_MAP_SCRIPT
};

#if defined(__WXMSW__)
#define DLG_SIZE wxSize(560, 550)
#else
#define DLG_SIZE wxSize(560, 700)
#endif


EntityPropertiesWindow::EntityPropertiesWindow(wxWindow* parent, std::shared_ptr<Landstalker::GameData> gd)
    : wxDialog(parent, wxID_ANY, "Edit Entity", wxDefaultPosition, DLG_SIZE, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
      m_gd(gd),
      m_room(0)
{
    m_chest_id = 0;
    m_chest_contents = 0;
    m_chest_flag = 0;
    m_prev_chest_flag = 0;
    m_prev_chest_contents = 0;

    wxArrayString entity_types;
    for (std::size_t i = 0; i < 256; ++i)
    {
        std::wstring entity_name = Landstalker::SpriteData::GetEntityDisplayName(i);
        entity_types.Add(Landstalker::StrWPrintf(L"[%02X] %ls", static_cast<int>(i), entity_name.c_str()));
    }
    wxArrayString behaviours;
    for (std::size_t i = 0; i < 1024; ++i)
    {
        std::wstring behaviour_name = Landstalker::SpriteData::GetBehaviourDisplayName(i);
        behaviours.Add(Landstalker::StrWPrintf(L"[%04d] %ls", static_cast<int>(i), behaviour_name.c_str()));
    }
    // Placeholder labels: SetEntity()'s RefreshDialogueNames() fills in the room's mapped
    // character names.
    wxArrayString dialogues;
    for (std::size_t i = 0; i < 64; ++i)
    {
        dialogues.Add(Landstalker::StrWPrintf(L"[%02d] ???", static_cast<int>(i)));
    }
    wxArrayString items;
    for (std::size_t i = 0; i < 64; ++i)
    {
        const auto item_name = i < gd->GetStringData()->GetItemNameCount()
            ? gd->GetStringData()->GetItemName(i) : L"???";
        items.Add(Landstalker::StrWPrintf(L"[%02X] %ls", static_cast<int>(i), item_name.c_str()));
    }

    wxBoxSizer* root_sizer = new wxBoxSizer(wxVERTICAL);
    this->SetSizer(root_sizer);

    m_notebook = new wxNotebook(this, wxID_ANY, wxDefaultPosition, wxDefaultSize);
    wxNotebook* notebook = m_notebook;
    root_sizer->Add(notebook, 1, wxALL | wxEXPAND, 5);

    wxPanel* properties_page = new wxPanel(notebook, wxID_ANY);
    wxBoxSizer* szr1 = new wxBoxSizer(wxVERTICAL);
    properties_page->SetSizer(szr1);
    notebook->AddPage(properties_page, _("Properties"), true);

    wxPanel* behaviour_page = new wxPanel(notebook, wxID_ANY);
    wxBoxSizer* behaviour_sizer = new wxBoxSizer(wxVERTICAL);
    behaviour_page->SetSizer(behaviour_sizer);
    notebook->AddPage(behaviour_page, _("Behaviour Script"), false);

    wxBoxSizer* behaviour_select_sizer = new wxBoxSizer(wxHORIZONTAL);
    behaviour_sizer->Add(behaviour_select_sizer, 0, wxALL | wxEXPAND, 5);
    behaviour_select_sizer->Add(new wxStaticText(behaviour_page, wxID_ANY, "Behaviour:"), 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    m_ctrl_behaviour_tab = new LookupChoiceControl(behaviour_page, ID_BEHAV, wxEmptyString, behaviours,
        wxDefaultPosition, wxDefaultSize);
    behaviour_select_sizer->Add(m_ctrl_behaviour_tab, 1, wxALL | wxEXPAND, 5);

    wxBoxSizer* behaviour_name_sizer = new wxBoxSizer(wxHORIZONTAL);
    behaviour_sizer->Add(behaviour_name_sizer, 0, wxALL | wxEXPAND, 5);
    behaviour_name_sizer->Add(new wxStaticText(behaviour_page, wxID_ANY, "Name:"), 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    m_ctrl_behaviour_name = new wxTextCtrl(behaviour_page, wxID_ANY, wxEmptyString, wxDefaultPosition,
        wxDefaultSize);
    behaviour_name_sizer->Add(m_ctrl_behaviour_name, 1, wxALL | wxEXPAND, 5);
    m_ctrl_behaviour_name_apply = new wxBitmapButton(behaviour_page, ID_BEHAV_NAME_APPLY,
        wxArtProvider::GetBitmap(wxART_TICK_MARK, wxART_BUTTON, wxSize(16, 16)),
        wxDefaultPosition,
        wxDefaultSize,
        wxBU_AUTODRAW);
    behaviour_name_sizer->Add(m_ctrl_behaviour_name_apply, 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    m_ctrl_behaviour_name_cancel = new wxBitmapButton(behaviour_page, ID_BEHAV_NAME_CANCEL,
        wxArtProvider::GetBitmap(wxART_CROSS_MARK, wxART_BUTTON, wxSize(16, 16)),
        wxDefaultPosition,
        wxDefaultSize,
        wxBU_AUTODRAW);
    behaviour_name_sizer->Add(m_ctrl_behaviour_name_cancel, 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);

    // Dialogue tab: maps the room's dialogue slots (the same list as the Properties tab's
    // Dialogue dropdown) to global character script entries via the RoomDialogueTable.
    // SetEntity() loads the room's mapping.
    wxPanel* dialogue_page = new wxPanel(notebook, wxID_ANY);
    wxBoxSizer* dialogue_sizer = new wxBoxSizer(wxVERTICAL);
    dialogue_page->SetSizer(dialogue_sizer);
    notebook->AddPage(dialogue_page, _("Dialogue"), false);
    m_dialogue_page = dialogue_page;

    dialogue_sizer->Add(new wxStaticText(dialogue_page, wxID_ANY, "Dialogue Mapping:"), 0, wxALL, 5);
    wxBoxSizer* dialogue_map_sizer = new wxBoxSizer(wxHORIZONTAL);
    dialogue_sizer->Add(dialogue_map_sizer, 0, wxALL | wxEXPAND, 5);
    dialogue_map_sizer->Add(new wxStaticText(dialogue_page, wxID_ANY, "Dialogue:"), 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    m_ctrl_dlg_map_dialogue = new LookupChoiceControl(dialogue_page, ID_DLG_MAP_DIALOGUE, wxEmptyString, dialogues,
        wxDefaultPosition, wxDefaultSize);
    dialogue_map_sizer->Add(m_ctrl_dlg_map_dialogue, 1, wxALL | wxEXPAND, 5);
    dialogue_map_sizer->Add(new wxStaticText(dialogue_page, wxID_ANY, "=>"), 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    dialogue_map_sizer->Add(new wxStaticText(dialogue_page, wxID_ANY, "Script:"), 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    wxArrayString script_characters;
    script_characters.Add(_("<None>"));
    for (std::size_t i = 0; i < 0x400; ++i)
    {
        script_characters.Add(Landstalker::StrWPrintf(L"[%03X] %ls", static_cast<int>(i), m_gd->GetStringData()->GetCharacterDisplayName(i).c_str()));
    }
    m_ctrl_dlg_map_script = new wxChoice(dialogue_page, ID_DLG_MAP_SCRIPT, wxDefaultPosition,
        wxDefaultSize, script_characters, 0);
    dialogue_map_sizer->Add(m_ctrl_dlg_map_script, 1, wxALL | wxEXPAND, 5);
    m_ctrl_dlg_map_hint = new wxStaticText(dialogue_page, wxID_ANY, wxEmptyString);
    m_ctrl_dlg_map_hint->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
    dialogue_sizer->Add(m_ctrl_dlg_map_hint, 0, wxLEFT | wxRIGHT | wxBOTTOM | wxEXPAND, 10);
    m_ctrl_dlg_map_hint->Hide();

    // Edit controls for the character script tree, mirroring the Characters script editor's
    // button row.
    wxBoxSizer* char_script_button_sizer = new wxBoxSizer(wxHORIZONTAL);
    dialogue_sizer->Add(char_script_button_sizer, 0, wxLEFT | wxRIGHT | wxEXPAND, 5);
    m_btn_char_add_child = new wxButton(dialogue_page, wxID_ANY, "Add Child");
    m_btn_char_add_sibling = new wxButton(dialogue_page, wxID_ANY, "Add Sibling");
    m_btn_char_remove = new wxButton(dialogue_page, wxID_ANY, "Remove");
    m_btn_char_move_up = new wxButton(dialogue_page, wxID_ANY, "Move Up");
    m_btn_char_move_down = new wxButton(dialogue_page, wxID_ANY, "Move Down");
    m_btn_char_add_child->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { ShowCharScriptAddMenu(true); });
    m_btn_char_add_sibling->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { ShowCharScriptAddMenu(false); });
    m_btn_char_remove->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { RemoveCharScriptItem(); });
    m_btn_char_move_up->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { MoveCharScriptItem(true); });
    m_btn_char_move_down->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { MoveCharScriptItem(false); });
    char_script_button_sizer->Add(m_btn_char_add_child, 0, wxRIGHT, 4);
    char_script_button_sizer->Add(m_btn_char_add_sibling, 0, wxRIGHT, 4);
    char_script_button_sizer->Add(m_btn_char_remove, 0, wxRIGHT, 4);
    char_script_button_sizer->Add(m_btn_char_move_up, 0, wxRIGHT, 4);
    char_script_button_sizer->Add(m_btn_char_move_down, 0);

    // The selected character's script tree - the same tree control the Characters script
    // editor uses, resolving against the shared four-table function pool. Building the
    // category tree is expensive, so it's deferred until this tab is first shown (see
    // UpdateCharScriptTree()).
    m_ctrl_char_script = new wxDataViewCtrl(dialogue_page, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxDV_SINGLE | wxDV_NO_HEADER);
    m_ctrl_char_script->AppendColumn(new wxDataViewColumn("Script", new ScriptActionRenderer(), 0, 500, wxALIGN_LEFT));
    m_ctrl_char_script->Bind(wxEVT_DATAVIEW_ITEM_EDITING_DONE, &EntityPropertiesWindow::OnCharScriptEditingDone, this);
    m_ctrl_char_script->Bind(wxEVT_DATAVIEW_SELECTION_CHANGED, &EntityPropertiesWindow::OnCharScriptSelectionChanged, this);
    m_ctrl_char_script->Bind(wxEVT_DATAVIEW_ITEM_ACTIVATED, &EntityPropertiesWindow::OnCharScriptItemActivated, this);
    m_ctrl_char_script->Disable();
    dialogue_sizer->Add(m_ctrl_char_script, 1, wxALL | wxEXPAND, 5);
    UpdateCharScriptButtons();
    notebook->Bind(wxEVT_NOTEBOOK_PAGE_CHANGED, &EntityPropertiesWindow::OnPageChanged, this);

    m_ctrl_dialog_header = new wxStaticText(properties_page, ID_HEADER, "Edit Entity", wxDefaultPosition, wxDefaultSize, 0);
    wxFont m_ctrl_dialog_header_font = wxSystemSettings::GetFont(wxSYS_DEFAULT_GUI_FONT);
    m_ctrl_dialog_header_font.SetWeight(wxFONTWEIGHT_BOLD);
    m_ctrl_dialog_header->SetFont(m_ctrl_dialog_header_font);
    szr1->Add(m_ctrl_dialog_header, 0, wxALL, 5);

    wxBoxSizer* szr2a = new wxBoxSizer(wxHORIZONTAL);

    szr1->Add(szr2a, 0, wxEXPAND, 0);
    szr2a->Add(new wxStaticText(properties_page, wxID_ANY, "Entity Type:"), 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    m_ctrl_entity_type = new LookupChoiceControl(properties_page, ID_TYPE, wxEmptyString, entity_types,
        wxDefaultPosition, wxDefaultSize);
    szr2a->Add(m_ctrl_entity_type, 1, wxALL | wxEXPAND, 5);

    szr1->Add(new wxStaticLine(properties_page), 0, wxALL | wxEXPAND, 0);
    wxBoxSizer* szr2b = new wxBoxSizer(wxHORIZONTAL);
    szr1->Add(szr2b, 0, wxEXPAND, 0);
    szr2b->Add(new wxStaticText(properties_page, wxID_ANY, "X:"), 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    m_ctrl_x = new wxSpinCtrlDouble(properties_page, ID_X, wxEmptyString, wxDefaultPosition,
        wxDefaultSize, wxSP_ARROW_KEYS, 0.5, 64.0, 32.0, 0.5);
    m_ctrl_x->SetSnapToTicks(true);
    szr2b->Add(m_ctrl_x, 1, wxALL | wxEXPAND, 5);
    szr2b->Add(new wxStaticText(properties_page, wxID_ANY, "Y:"), 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    m_ctrl_y = new wxSpinCtrlDouble(properties_page, ID_Y, wxEmptyString, wxDefaultPosition,
        wxDefaultSize, wxSP_ARROW_KEYS, 0.5, 64.0, 32.0, 0.5);
    m_ctrl_y->SetSnapToTicks(true);
    szr2b->Add(m_ctrl_y, 1, wxALL | wxEXPAND, 5);
    szr2b->Add(new wxStaticText(properties_page, wxID_ANY, "Z:"), 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    m_ctrl_z = new wxSpinCtrlDouble(properties_page, ID_Z, wxEmptyString, wxDefaultPosition,
        wxDefaultSize, wxSP_ARROW_KEYS, 0.0, 15.5, 0.0, 0.5);
    m_ctrl_z->SetSnapToTicks(true);
    szr2b->Add(m_ctrl_z, 1, wxALL | wxEXPAND, 5);

    wxBoxSizer* szr2c = new wxBoxSizer(wxHORIZONTAL);
    szr1->Add(szr2c, 0, wxALL | wxEXPAND, 0);
    szr2c->Add(new wxStaticText(properties_page, wxID_ANY, "Orientation:"), 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    wxArrayString orientation_choices;
    orientation_choices.Add(wxT("[0] North East"));
    orientation_choices.Add(wxT("[1] South East"));
    orientation_choices.Add(wxT("[2] South West"));
    orientation_choices.Add(wxT("[3] North West"));
    m_ctrl_orientation = new wxChoice(properties_page, ID_ROT, wxDefaultPosition, wxDefaultSize, orientation_choices, 0);
    szr2c->Add(m_ctrl_orientation, 2, wxALL | wxEXPAND, 5);

    szr2c->Add(new wxStaticText(properties_page, wxID_ANY, "Speed:"), 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    m_ctrl_speed = new wxSpinCtrl(properties_page, ID_SPD, wxT("0"), wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS);
    m_ctrl_speed->SetRange(0, 7);
    m_ctrl_speed->SetIncrement(1);
    szr2c->Add(m_ctrl_speed, 1, wxALL | wxEXPAND, 5);

    wxBoxSizer* szr2d = new wxBoxSizer(wxHORIZONTAL);
    szr1->Add(szr2d, 0, wxALL | wxEXPAND, 0);

    szr2d->Add(new wxStaticText(properties_page, wxID_ANY, "Palette:"), 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    wxArrayString palette_choices;
    palette_choices.Add(wxT("[0] Room"));
    palette_choices.Add(wxT("[1] Sprite Lo/Hi"));
    palette_choices.Add(wxT("[2] Player"));
    palette_choices.Add(wxT("[3] Sprite Lo, HUD"));
    m_ctrl_palette = new wxChoice(properties_page, ID_PAL, wxDefaultPosition, wxDefaultSize, palette_choices, 0);
    szr2d->Add(m_ctrl_palette, 1, wxALL | wxEXPAND, 5);

    szr2d->Add(new wxStaticText(properties_page, wxID_ANY, "Dialogue:"), 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    m_ctrl_dialogue = new LookupChoiceControl(properties_page, ID_DLG, wxEmptyString, dialogues,
        wxDefaultPosition, wxDefaultSize);
    szr2d->Add(m_ctrl_dialogue, 1, wxALL | wxEXPAND, 5);

    wxBoxSizer* szr2e = new wxBoxSizer(wxHORIZONTAL);

    szr2e->Add(new wxStaticText(properties_page, wxID_ANY, "Behaviour:"), 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    m_ctrl_behaviour = new LookupChoiceControl(properties_page, ID_BEHAV, wxEmptyString, behaviours,
        wxDefaultPosition, wxDefaultSize);
    szr2e->Add(m_ctrl_behaviour, 1, wxALL | wxEXPAND, 5);
    szr1->Add(szr2e, 0, wxALL | wxEXPAND, 0);
    szr1->Add(new wxStaticLine(properties_page), 0, wxALL | wxEXPAND, 0);
    wxGridSizer* szr2f = new wxGridSizer(3, 3, 0, 0);
    szr1->Add(szr2f, 2, wxALL | wxEXPAND, 5);

    m_ctrl_hostile = new wxCheckBox(properties_page, ID_FH, _("Hostile"), wxDefaultPosition, wxDefaultSize, 0);
    szr2f->Add(m_ctrl_hostile, 0, wxALL, 5);

    m_ctrl_no_rotate = new wxCheckBox(properties_page, ID_FR, _("No Rotate"), wxDefaultPosition, wxDefaultSize, 0);
    szr2f->Add(m_ctrl_no_rotate, 0, wxALL, 5);

    m_ctrl_no_pickup = new wxCheckBox(properties_page, ID_FP, _("No Pickup"), wxDefaultPosition, wxDefaultSize, 0);
    szr2f->Add(m_ctrl_no_pickup, 0, wxALL, 5);

    m_ctrl_has_dialogue = new wxCheckBox(properties_page, ID_FD, _("Has Dialogue"), wxDefaultPosition, wxDefaultSize, 0);
    szr2f->Add(m_ctrl_has_dialogue, 0, wxALL, 5);

    m_ctrl_visible = new wxCheckBox(properties_page, ID_FV, _("Visible"), wxDefaultPosition, wxDefaultSize, 0);
    szr2f->Add(m_ctrl_visible, 0, wxALL, 5);

    m_ctrl_solid = new wxCheckBox(properties_page, ID_FS, _("Solid"), wxDefaultPosition, wxDefaultSize, 0);
    szr2f->Add(m_ctrl_solid, 0, wxALL, 5);

    m_ctrl_has_gravity = new wxCheckBox(properties_page, ID_FG, _("Gravity"), wxDefaultPosition, wxDefaultSize, 0);
    szr2f->Add(m_ctrl_has_gravity, 0, wxALL, 5);

    m_ctrl_has_friction = new wxCheckBox(properties_page, ID_FF, _("Friction"), wxDefaultPosition, wxDefaultSize, 0);
    szr2f->Add(m_ctrl_has_friction, 0, wxALL, 5);

    m_ctrl_reserved = new wxCheckBox(properties_page, ID_FX, _("Reserved"), wxDefaultPosition, wxDefaultSize, 0);
    szr2f->Add(m_ctrl_reserved, 0, wxALL, 5);

    szr1->Add(new wxStaticLine(properties_page), 0, wxALL | wxEXPAND, 0);
    wxBoxSizer* szr2g = new wxBoxSizer(wxHORIZONTAL);
    szr1->Add(szr2g, 1, wxALL | wxEXPAND, 5);

    m_ctrl_copy_tiles = new wxCheckBox(properties_page, ID_FT, _("Copy Tiles"), wxDefaultPosition, wxDefaultSize, 0);
    szr2g->Add(m_ctrl_copy_tiles, 1, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    szr2g->Add(new wxStaticText(properties_page, wxID_ANY, _("Tile Source:")), 0, wxALL | wxALIGN_LEFT | wxALIGN_CENTER_VERTICAL, 5);
    m_ctrl_copy_source = new wxSpinCtrl(properties_page, ID_CPYSRC, "0", wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS);
    m_ctrl_copy_source->SetRange(0, 15);
    m_ctrl_copy_source->SetIncrement(1);
    szr2g->Add(m_ctrl_copy_source, 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);

    
    szr1->Add(new wxStaticLine(properties_page), 0, wxALL | wxEXPAND, 0);
    m_chest_label = new wxStaticText(properties_page, wxID_ANY, "Chest Options (Chest ID: N/A)", wxDefaultPosition, wxDefaultSize, 0);
    wxFont font = m_chest_label->GetFont();
    font.SetWeight(wxFONTWEIGHT_BOLD);
    m_chest_label->SetFont(font);
    szr1->Add(m_chest_label, 0, wxALL | wxALIGN_LEFT, 5);
    wxBoxSizer* szr2h = new wxBoxSizer(wxHORIZONTAL);
    szr1->Add(szr2h, 0, wxALL | wxEXPAND, 5);
    szr2h->Add(new wxStaticText(properties_page, wxID_ANY, _("Copy from previous room:"), wxDefaultPosition, wxDefaultSize), 0, wxALIGN_CENTER_VERTICAL);
    m_ctrl_chest_prev = new wxCheckBox(properties_page, ID_CHEST_PREV, _(" - Setting applies to whole room!"), wxDefaultPosition, wxDefaultSize, 0);
    szr2h->Add(m_ctrl_chest_prev, 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    wxBoxSizer* szr2i = new wxBoxSizer(wxHORIZONTAL);
    szr1->Add(szr2i, 0, wxALL | wxEXPAND, 5);
    szr2i->Add(new wxStaticText(properties_page, wxID_ANY, "Chest Flag ID:", wxDefaultPosition, wxDefaultSize, 0), 0, wxALL | wxALIGN_LEFT | wxALIGN_CENTER_VERTICAL, 5);
    m_ctrl_chest_idx = new wxTextCtrl(properties_page, ID_CHEST_IDX, wxT(""), wxDefaultPosition, wxDLG_UNIT(this, wxSize(60, -1)), wxTE_READONLY);
    szr2i->Add(m_ctrl_chest_idx, 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    szr2i->Add(new wxStaticText(properties_page, wxID_ANY, "Chest Contents:", wxDefaultPosition, wxDefaultSize, 0), 0, wxALL | wxALIGN_LEFT | wxALIGN_CENTER_VERTICAL, 5);
    m_ctrl_chest_content = new LookupChoiceControl(properties_page, ID_CHEST_CONTENT, "", items, wxDefaultPosition, wxDLG_UNIT(this, wxSize(150, -1)));
    szr2i->Add(m_ctrl_chest_content, 1, wxALL | wxALIGN_CENTER_VERTICAL, 5);

    // The same command-list control the Behaviour Script Editor uses (including its
    // append/insert/delete/move buttons) - edits commit straight into SpriteData through its
    // model, so unlike the rest of this dialog they are not gated on OK (the same live-commit
    // semantics the character script tree on the Dialogue tab has).
    m_ctrl_behaviour_script = new BehaviourScriptEditorCtrl(behaviour_page);
    m_ctrl_behaviour_script->SetGameData(gd);
    behaviour_sizer->Add(m_ctrl_behaviour_script, 1, wxALL | wxEXPAND, 5);

    behaviour_sizer->Add(new wxStaticText(behaviour_page, wxID_ANY, "Also Used By:"), 0, wxLEFT | wxRIGHT | wxTOP, 10);
    m_ctrl_behaviour_usage = new wxTextCtrl(
        behaviour_page,
        wxID_ANY,
        wxEmptyString,
        wxDefaultPosition,
        wxDLG_UNIT(this, wxSize(-1, 35)),
        wxTE_MULTILINE | wxTE_READONLY | wxTE_RICH2 | wxTE_DONTWRAP);
    behaviour_sizer->Add(m_ctrl_behaviour_usage, 0, wxALL | wxEXPAND, 5);

    root_sizer->Add(new wxStaticLine(this), 0, wxALL | wxEXPAND, 0);
    root_sizer->Add(new wxStaticText(this, wxID_ANY,
        _("Script edits and applied names are saved immediately, even on Cancel.")), 0, wxLEFT | wxRIGHT, 8);
    auto* buttons = new wxStdDialogButtonSizer();
    root_sizer->Add(buttons, 0, wxALL | wxEXPAND, 5);
    m_btn_ok = new wxButton(this, wxID_OK, wxT(""), wxDefaultPosition, wxDefaultSize, 0);
    m_btn_ok->SetDefault();
    buttons->AddButton(m_btn_ok);
    auto* cancel = new wxButton(this, wxID_CANCEL, wxT(""), wxDefaultPosition, wxDefaultSize, 0);
    buttons->AddButton(cancel);
    buttons->Realize();

    SetMinClientSize(root_sizer->GetMinSize());
    CentreOnParent(wxBOTH);
    SetAffirmativeId(wxID_OK);
    SetEscapeId(wxID_CANCEL);

    m_btn_ok->Bind(wxEVT_BUTTON, &EntityPropertiesWindow::OnClickOK, this);
    m_ctrl_entity_type->Bind(wxEVT_CHOICE, &EntityPropertiesWindow::OnChange, this);
    m_ctrl_behaviour->Bind(wxEVT_CHOICE, &EntityPropertiesWindow::OnChange, this);
    m_ctrl_behaviour_tab->Bind(wxEVT_CHOICE, &EntityPropertiesWindow::OnChange, this);
    m_ctrl_behaviour_name_apply->Bind(wxEVT_BUTTON, &EntityPropertiesWindow::OnApplyBehaviourName, this);
    m_ctrl_behaviour_name_cancel->Bind(wxEVT_BUTTON, &EntityPropertiesWindow::OnCancelBehaviourName, this);
    m_ctrl_chest_prev->Bind(wxEVT_CHECKBOX, &EntityPropertiesWindow::OnChange, this);
    m_ctrl_chest_content->Bind(wxEVT_CHOICE, [this](wxCommandEvent& evt) {
        if (m_ctrl_chest_content->IsEnabled())
            m_chest_contents = static_cast<uint8_t>(evt.GetInt());
    });
    m_ctrl_copy_tiles->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent& evt) {
        m_ctrl_copy_source->Enable(evt.IsChecked());
    });
    m_ctrl_dialogue->Bind(wxEVT_CHOICE, [this](wxCommandEvent& evt) {
        m_ctrl_dlg_map_dialogue->SetSelection(evt.GetInt());
        RefreshDialogueMapScript();
    });
    m_ctrl_dlg_map_dialogue->Bind(wxEVT_CHOICE, &EntityPropertiesWindow::OnDialogueMapDialogueChange, this);
    m_ctrl_dlg_map_script->Bind(wxEVT_CHOICE, &EntityPropertiesWindow::OnDialogueMapScriptChange, this);
}

bool EntityPropertiesWindow::SetEntity(int id, uint16_t room, const std::vector<Landstalker::Entity>& entities)
{
    if (id <= 0 || static_cast<std::size_t>(id) > entities.size() || room >= m_gd->GetRoomData()->GetRoomCount())
        return false;
    wxWindowUpdateLocker lock(this);
    m_edits = {};
    m_entity_id = id;
    m_entity = entities[id - 1];
    m_was_chest = m_entity.IsChest();
    m_chest_count = static_cast<int>(std::count_if(entities.begin(), entities.end(),
        [](const auto& entity) { return entity.IsChest(); }));
    m_room = room;

    m_chest_id = 0;
    for (int i = 0; i < id - 1; ++i)
    {
        if (entities[i].IsChest())
        {
            m_chest_id++;
        }
    }
    auto chests = m_gd->GetRoomData()->GetChestsForRoom(m_room);
    m_chest_contents = m_was_chest && m_chest_id < static_cast<int>(chests.size()) ? chests[m_chest_id] : 0;
    m_chest_flag = m_gd->GetRoomData()->GetChestFlagBaseForRoom(m_room) + m_chest_id;
    m_prev_chest_flag = (m_room == 0 ? 0 : m_gd->GetRoomData()->GetChestFlagBaseForRoom(m_room - 1)) + m_chest_id;
    m_prev_chest_contents = m_gd->GetRoomData()->GetChestContentsFromFlag(m_prev_chest_flag);

    const auto& entity = m_entity;
    m_ctrl_dialog_header->SetLabel(Landstalker::StrPrintf("Edit Entity %d", id));
    m_ctrl_entity_type->SetSelection(entity.GetType());
    m_ctrl_x->SetValue(entity.GetXDbl());
    m_ctrl_y->SetValue(entity.GetYDbl());
    m_ctrl_z->SetValue(entity.GetZDbl());
    m_ctrl_orientation->SetSelection(static_cast<int>(entity.GetOrientation()));
    m_ctrl_speed->SetValue(entity.GetSpeed());
    m_ctrl_palette->SetSelection(entity.GetPalette());
    m_ctrl_dialogue->SetSelection(entity.GetDialogue());
    m_ctrl_hostile->SetValue(entity.IsHostile());
    m_ctrl_no_rotate->SetValue(entity.NoRotate());
    m_ctrl_no_pickup->SetValue(entity.NoPickup());
    m_ctrl_has_dialogue->SetValue(entity.HasDialogue());
    m_ctrl_visible->SetValue(entity.IsVisible());
    m_ctrl_solid->SetValue(entity.IsSolid());
    m_ctrl_has_gravity->SetValue(entity.HasGravity());
    m_ctrl_has_friction->SetValue(entity.HasFriction());
    m_ctrl_reserved->SetValue(entity.IsReservedSet());
    m_ctrl_copy_tiles->SetValue(entity.IsTileCopySet());
    m_ctrl_copy_source->SetValue(entity.GetCopySource());
    m_ctrl_copy_source->Enable(entity.IsTileCopySet());
    m_ctrl_chest_prev->SetValue(m_gd->GetRoomData()->GetNoChestFlagForRoom(m_room));

    // Refresh the script and usage the next time the behaviour tab is opened.
    m_current_behaviour_id = wxNOT_FOUND;
    m_loaded_behaviour = wxNOT_FOUND;
    m_ctrl_behaviour->SetSelection(entity.GetBehaviour());
    m_ctrl_behaviour_tab->SetSelection(entity.GetBehaviour());

    // Room dialogue mapping: reload and refresh the slot names in both dialogue dropdowns.
    // Scripts may have changed since the last open, so the character tree is stale; it is
    // rebuilt when the Dialogue tab is next shown.
    m_dialogue_map = m_gd->GetStringData()->GetRoomCharacters(m_room);
    m_dialogue_map_orig = m_dialogue_map;
    m_char_tree_stale = true;
    m_ctrl_dlg_map_dialogue->SetSelection(entity.GetDialogue());
    RefreshDialogueNames();
    m_notebook->ChangeSelection(0);
    RefreshDialogueMapScript();

    UpdateUI();
    m_btn_ok->SetFocus();
    return true;
}

EntityPropertiesWindow::~EntityPropertiesWindow()
{
    // The control is a child window and outlives the tree it references.
    DetachCharScriptModel();
}

void EntityPropertiesWindow::UpdateUI()
{
    const int behaviour = SelectionOr(m_ctrl_behaviour, m_entity.GetBehaviour());
    UpdateBehaviourControls(behaviour);
    if (m_notebook->GetSelection() == 1 && m_loaded_behaviour != behaviour)
    {
        UpdateBehaviourScript(behaviour);
        UpdateBehaviourUsage(behaviour);
        m_loaded_behaviour = behaviour;
    }

    const bool chest = SelectionOr(m_ctrl_entity_type, m_entity.GetType()) == 0x12;
    const bool shared = m_ctrl_chest_prev->GetValue();
    m_chest_label->SetLabel(chest ? wxString::Format("Chest Options (Chest ID %d)", m_chest_id)
                                  : _("Chest Options (N/A)"));
    m_ctrl_chest_prev->Enable(chest && (m_room != 0 || shared));
    m_ctrl_chest_content->Enable(chest && !shared);
    if (chest)
    {
        m_ctrl_chest_idx->ChangeValue(wxString::Format("0x%02X", shared ? m_prev_chest_flag : m_chest_flag));
        const auto item = shared ? m_prev_chest_contents : m_chest_contents;
        if (item < m_ctrl_chest_content->GetCount())
            m_ctrl_chest_content->SetSelection(item);
        else
            m_ctrl_chest_content->ChangeValue(wxString::Format("[%02X] Unknown", item));
    }
    else
    {
        m_ctrl_chest_idx->ChangeValue("");
        m_ctrl_chest_content->ChangeValue("");
    }
}

void EntityPropertiesWindow::UpdateBehaviourControls(int behaviour_id)
{
    if (behaviour_id == wxNOT_FOUND)
    {
        return;
    }

    if (m_ctrl_behaviour->GetSelection() != behaviour_id)
    {
        m_ctrl_behaviour->SetSelection(behaviour_id);
    }
    if (m_ctrl_behaviour_tab->GetSelection() != behaviour_id)
    {
        m_ctrl_behaviour_tab->SetSelection(behaviour_id);
    }

    if (m_current_behaviour_id != behaviour_id)
    {
        m_current_behaviour_id = behaviour_id;
        m_ctrl_behaviour_name->ChangeValue(Landstalker::SpriteData::GetBehaviourDisplayName(behaviour_id));
    }
}

void EntityPropertiesWindow::UpdateBehaviourScript(int behaviour_id)
{
    if (!m_gd || !m_gd->GetSpriteData())
    {
        return;
    }

    m_ctrl_behaviour_script->FinishEditing();
    m_ctrl_behaviour_script->Open(behaviour_id);
}

void EntityPropertiesWindow::UpdateBehaviourUsage(int behaviour_id)
{
    if (!m_gd || !m_gd->GetRoomData() || !m_gd->GetSpriteData())
    {
        m_ctrl_behaviour_usage->ChangeValue(_("No game data loaded."));
        return;
    }

    wxString usage;
    int use_count = 0;
    constexpr int max_visible_usage = 10;
    for (std::size_t room = 0; room < m_gd->GetRoomData()->GetRoomCount(); ++room)
    {
        const auto entities = m_gd->GetSpriteData()->GetRoomEntities(static_cast<uint16_t>(room));
        for (std::size_t entity_idx = 0; entity_idx < entities.size(); ++entity_idx)
        {
            const auto& entity = entities[entity_idx];
            if ((room == m_room && entity_idx + 1 == static_cast<std::size_t>(m_entity_id)) ||
                entity.GetBehaviour() != behaviour_id)
            {
                continue;
            }

            if (use_count < max_visible_usage)
            {
                if (!usage.IsEmpty())
                {
                    usage += "\n";
                }
                usage += Landstalker::StrWPrintf(L"[%03d] %ls - Entity %d, %ls",
                    static_cast<int>(room),
                    m_gd->GetRoomData()->GetRoomDisplayName(static_cast<uint16_t>(room)).c_str(),
                    static_cast<int>(entity_idx + 1),
                    Landstalker::SpriteData::GetEntityDisplayName(entity.GetType()).c_str());
            }
            ++use_count;
        }
    }

    if (use_count == 0)
    {
        usage = _("No other room entities use this behaviour.");
    }
    else if (use_count > max_visible_usage)
    {
        usage += Landstalker::StrPrintf("\n...and %d more", use_count - max_visible_usage);
    }
    m_ctrl_behaviour_usage->ChangeValue(usage);
}

bool EntityPropertiesWindow::ApplyBehaviourNameChange()
{
    const int behaviour_id = SelectionOr(m_ctrl_behaviour, m_entity.GetBehaviour());
    const std::wstring behaviour_name = m_ctrl_behaviour_name->GetValue().ToStdWstring();
    if (behaviour_name == Landstalker::SpriteData::GetBehaviourDisplayName(behaviour_id)) return true;
    if (behaviour_name.empty() ||
        behaviour_name == Landstalker::utf8_to_wstr(Landstalker::Behaviours::GetScriptName(behaviour_id)))
    {
        // No label: the script goes by its canonical name (BehaviourNNN).
        Landstalker::Labels::Remap(Landstalker::Labels::C_BEHAVIOURS, { { behaviour_id, -1 } });
    }
    else if (BehaviourScriptDataViewModel::IsOtherScriptName(behaviour_id, behaviour_name))
    {
        wxMessageBox(_("This is the canonical name of another behaviour script (BehaviourNNN): "
            "as a display name it would pass for that script."), _("Invalid Behaviour Name"), wxOK | wxICON_ERROR, this);
        return false;
    }
    else if (!Landstalker::Labels::Update(Landstalker::Labels::C_BEHAVIOURS, behaviour_id, behaviour_name))
    {
        wxMessageBox(_("Behaviour name must be unique and valid."), _("Invalid Behaviour Name"), wxOK | wxICON_ERROR, this);
        return false;
    }

    const std::wstring shown_name = Landstalker::SpriteData::GetBehaviourDisplayName(behaviour_id);
    m_ctrl_behaviour_name->ChangeValue(shown_name);
    const wxString display_name = Landstalker::StrWPrintf(L"[%04d] %ls", behaviour_id, shown_name.c_str());
    m_ctrl_behaviour->SetString(behaviour_id, display_name);
    m_ctrl_behaviour_tab->SetString(behaviour_id, display_name);
    return true;
}

void EntityPropertiesWindow::RevertBehaviourNameChange()
{
    const int behaviour_id = SelectionOr(m_ctrl_behaviour, m_entity.GetBehaviour());
    m_ctrl_behaviour_name->ChangeValue(Landstalker::SpriteData::GetBehaviourDisplayName(behaviour_id));
}

void EntityPropertiesWindow::OnChange(wxCommandEvent& e)
{
    const auto* event_object = e.GetEventObject();
    if (event_object == m_ctrl_behaviour_tab)
    {
        m_ctrl_behaviour->SetSelection(SelectionOr(m_ctrl_behaviour_tab, m_entity.GetBehaviour()));
    }
    else if (event_object == m_ctrl_behaviour)
    {
        m_ctrl_behaviour_tab->SetSelection(SelectionOr(m_ctrl_behaviour, m_entity.GetBehaviour()));
    }

    UpdateUI();
    e.Skip();
}

void EntityPropertiesWindow::RefreshDialogueMapScript()
{
    const int dialogue = m_ctrl_dlg_map_dialogue->GetSelection();
    const bool hint_was_shown = m_ctrl_dlg_map_hint->IsShown();
    if (dialogue < 0)
    {
        m_ctrl_dlg_map_script->SetSelection(0);
        m_ctrl_dlg_map_script->Disable();
        m_ctrl_dlg_map_hint->Hide();
    }
    else if (static_cast<std::size_t>(dialogue) > m_dialogue_map.size())
    {
        // The mapping list is contiguous (dialogue slot = list index), so a slot past the
        // next unmapped one can't be mapped without inventing the entries in between.
        m_ctrl_dlg_map_script->SetSelection(0);
        m_ctrl_dlg_map_script->Disable();
        m_ctrl_dlg_map_hint->SetLabel(Landstalker::StrPrintf(
            "This dialogue cannot be mapped yet: dialogues must be mapped in order, and the "
            "next unmapped dialogue is [%02d].", static_cast<int>(m_dialogue_map.size())));
        m_ctrl_dlg_map_hint->Wrap(m_ctrl_dlg_map_hint->GetParent()->GetClientSize().GetWidth() - 20);
        m_ctrl_dlg_map_hint->Show();
    }
    else
    {
        m_ctrl_dlg_map_script->Enable();
        m_ctrl_dlg_map_hint->Hide();
        // Index 0 is "<None>": the first slot past the end of the room's mapping list.
        if (static_cast<std::size_t>(dialogue) < m_dialogue_map.size())
        {
            const unsigned index = m_dialogue_map[dialogue] + 1;
            m_ctrl_dlg_map_script->SetSelection(index < m_ctrl_dlg_map_script->GetCount()
                ? static_cast<int>(index) : wxNOT_FOUND);
        }
        else
        {
            m_ctrl_dlg_map_script->SetSelection(0);
        }
    }
    if (m_ctrl_dlg_map_hint->IsShown() || hint_was_shown)
    {
        m_ctrl_dlg_map_hint->GetParent()->Layout();
    }
    UpdateCharScriptTree();
}

void EntityPropertiesWindow::CommitCharScriptEditing()
{
    if (!m_ctrl_char_script)
    {
        return;
    }
    wxDataViewColumn* column = m_ctrl_char_script->GetColumn(0);
    wxDataViewRenderer* renderer = column ? column->GetRenderer() : nullptr;
    if (renderer && renderer->GetEditorCtrl())
    {
        // Pulls the editor's value through the model (SetValue -> SyncToScriptTable) and
        // closes the editor; an invalid value is simply dropped, as if editing were escaped.
        renderer->FinishEditing();
    }
}

void EntityPropertiesWindow::DetachCharScriptModel()
{
    if (!m_ctrl_char_script->GetModel()) return;
    ++m_tree_generation;
    m_ctrl_char_script->UnselectAll();
    AssociateDataViewModel(m_ctrl_char_script, nullptr);
}

void EntityPropertiesWindow::UpdateCharScriptTree()
{
    // Commit (rather than discard) any in-place edit before the model is swapped out from
    // under it - switching character or tab is navigation, not a request to abandon the edit.
    CommitCharScriptEditing();

    // Building the character category tree is the expensive part of this dialog; don't pay
    // for it until the Dialogue tab is actually shown (OnPageChanged re-runs this then).
    const int selection = m_ctrl_dlg_map_script->IsEnabled() ? m_ctrl_dlg_map_script->GetSelection() : 0;
    if (m_notebook->GetCurrentPage() != m_dialogue_page || selection <= 0 ||
        !m_gd->GetScriptData() || !m_gd->GetScriptData()->GetCharFuncs())
    {
        DetachCharScriptModel();
        if (m_char_tree_stale)
        {
            m_char_models.clear();
            m_char_tree = ScriptTreeNode{};
        }
        m_ctrl_char_script->Disable();
        UpdateCharScriptButtons();
        return;
    }
    if (m_char_tree_stale)
    {
        DetachCharScriptModel();
        m_char_models.clear();
        m_char_tree = ScriptTreeNode::BuildCategoryTree(m_gd, 2);
        m_char_tree.SetParent();
        m_char_models.resize(m_char_tree.children.size());
        m_char_tree_stale = false;
    }

    const int char_id = selection - 1;
    // The last child is the synthesised "Other Functions" entry, not a character.
    const int char_count = static_cast<int>(m_char_tree.children.size()) - 1;
    if (char_id >= char_count)
    {
        DetachCharScriptModel();
        m_ctrl_char_script->Disable();
        UpdateCharScriptButtons();
        return;
    }

    m_ctrl_char_script->Enable();
    if (!m_char_models[char_id])
    {
        auto it = m_char_tree.children.begin();
        std::advance(it, char_id);
        m_char_models[char_id] = wxObjectDataPtr<ScriptTreeDataViewModel>(new ScriptTreeDataViewModel(
            *it, m_gd->GetScriptData()->GetCharFuncs(), m_gd,
            { m_gd->GetScriptData()->GetCharFuncs(), m_gd->GetScriptData()->GetCutsceneFuncs(),
              m_gd->GetScriptData()->GetShopFuncs(), m_gd->GetScriptData()->GetItemFuncs() }));
    }
    if (m_ctrl_char_script->GetModel() == m_char_models[char_id].get()) return;
    ++m_tree_generation;
    wxWindowUpdateLocker lock(m_ctrl_char_script);
    m_ctrl_char_script->UnselectAll();
    AssociateDataViewModel(m_ctrl_char_script, m_char_models[char_id].get());
    wxDataViewItemArray children;
    m_char_models[char_id]->GetChildren(wxDataViewItem(), children);
    for (const auto& child : children)
    {
        m_ctrl_char_script->ExpandChildren(child);
    }
    UpdateCharScriptButtons();
}

void EntityPropertiesWindow::RebuildCharScriptTree()
{
    m_char_tree_stale = true;
    UpdateCharScriptTree();
}

void EntityPropertiesWindow::OnPageChanged(wxBookCtrlEvent& e)
{
    // The character tree defers its (expensive) build until the Dialogue tab is shown.
    if (m_notebook->GetSelection() == 1)
    {
        UpdateUI();
    }
    else if (m_notebook->GetCurrentPage() == m_dialogue_page)
    {
        UpdateCharScriptTree();
    }
    e.Skip();
}

ScriptTreeDataViewModel* EntityPropertiesWindow::GetCharScriptModel() const
{
    if (!m_ctrl_char_script || !m_ctrl_char_script->IsEnabled())
    {
        return nullptr;
    }
    return static_cast<ScriptTreeDataViewModel*>(m_ctrl_char_script->GetModel());
}

void EntityPropertiesWindow::UpdateCharScriptButtons()
{
    ScriptTreeDataViewModel* model = GetCharScriptModel();
    const wxDataViewItem selected = model ? m_ctrl_char_script->GetSelection() : wxDataViewItem();
    m_btn_char_add_child->Enable(model && !model->GetAddChildOptions(selected).empty());
    m_btn_char_add_sibling->Enable(model && !model->GetAddSiblingOptions(selected).empty());
    m_btn_char_remove->Enable(model && model->CanRemoveItem(selected));
    m_btn_char_move_up->Enable(model && model->CanMoveItemUp(selected));
    m_btn_char_move_down->Enable(model && model->CanMoveItemDown(selected));
}

void EntityPropertiesWindow::ShowCharScriptAddMenu(bool child)
{
    constexpr int ADD_MENU_BASE = 21000;
    ScriptTreeDataViewModel* model = GetCharScriptModel();
    if (!model)
    {
        return;
    }

    wxDataViewItem selected = m_ctrl_char_script->GetSelection();
    std::vector<ScriptTreeAddOption> options = child ? model->GetAddChildOptions(selected) : model->GetAddSiblingOptions(selected);
    if (options.empty())
    {
        UpdateCharScriptButtons();
        return;
    }

    wxMenu menu;
    for (std::size_t i = 0; i < options.size(); ++i)
    {
        menu.Append(ADD_MENU_BASE + static_cast<int>(i), options.at(i).label);
    }

    const auto generation = m_tree_generation;
    const int selection = GetPopupMenuSelectionFromUser(menu);
    if (generation != m_tree_generation) return;
    if (selection < ADD_MENU_BASE || static_cast<std::size_t>(selection - ADD_MENU_BASE) >= options.size())
    {
        return;
    }

    const ScriptTreeAddOption& option = options.at(selection - ADD_MENU_BASE);
    wxDataViewItem added = child ? model->AddChild(selected, option) : model->AddSibling(selected, option);
    if (added.IsOk())
    {
        if (child)
        {
            m_ctrl_char_script->Expand(selected);
        }
        m_ctrl_char_script->Expand(added);
        m_ctrl_char_script->Select(added);
        m_ctrl_char_script->EnsureVisible(added);
    }
    UpdateCharScriptButtons();
}

void EntityPropertiesWindow::RemoveCharScriptItem()
{
    ScriptTreeDataViewModel* model = GetCharScriptModel();
    if (!model)
    {
        return;
    }

    wxDataViewItem selected = m_ctrl_char_script->GetSelection();
    if (!model->CanRemoveItem(selected))
    {
        UpdateCharScriptButtons();
        return;
    }

    const auto generation = m_tree_generation;
    if (wxMessageBox("Remove the selected script item?", "Remove", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES)
    {
        return;
    }

    if (generation != m_tree_generation) return;
    // Same policy as the Characters script editor: removing a subtree can drop the only
    // reference to an embedded function, so rebuild the category unless the removal is
    // reference-free and inside a standalone function. Both checks walk the subtree, so
    // they must run before the node is destroyed.
    const bool need_rebuild = model->SubtreeAffectsReferences(selected)
        || !model->IsInsideStandaloneFunction(selected);
    model->RemoveItem(selected);
    if (need_rebuild)
    {
        RebuildCharScriptTree();
    }
    else
    {
        UpdateCharScriptButtons();
    }
}

void EntityPropertiesWindow::MoveCharScriptItem(bool up)
{
    ScriptTreeDataViewModel* model = GetCharScriptModel();
    if (!model)
    {
        return;
    }

    const wxDataViewItem selected = m_ctrl_char_script->GetSelection();
    const wxDataViewItem moved = up ? model->MoveItemUp(selected) : model->MoveItemDown(selected);
    if (moved.IsOk())
    {
        m_ctrl_char_script->Select(moved);
        m_ctrl_char_script->EnsureVisible(moved);
    }
    UpdateCharScriptButtons();
}

void EntityPropertiesWindow::OnCharScriptSelectionChanged(wxDataViewEvent& e)
{
    UpdateCharScriptButtons();
    e.Skip();
}

void EntityPropertiesWindow::OnCharScriptItemActivated(wxDataViewEvent& e)
{
    ScriptTreeDataViewModel* model = GetCharScriptModel();

    // A Custom ASM block is edited as a whole in a multi-line dialog rather than in place -
    // activating either the block itself or any of its instruction lines opens it.
    const wxDataViewItem asm_block = (model && e.GetItem().IsOk())
        ? model->GetCustomAsmBlock(e.GetItem()) : wxDataViewItem();
    if (model && asm_block.IsOk())
    {
        wxTextEntryDialog dialog(this,
                                 "Edit the custom assembler block, one instruction per line:",
                                 "Custom ASM",
                                 model->GetCustomAsmText(asm_block),
                                 wxTextEntryDialogStyle | wxTE_MULTILINE);
        const auto generation = m_tree_generation;
        if (dialog.ShowModal() == wxID_OK && generation == m_tree_generation)
        {
            if (model->ApplyCustomAsm(asm_block, dialog.GetValue()))
            {
                // ASM lines can mention function labels, which feeds the reference analysis.
                RebuildCharScriptTree();
            }
            else
            {
                wxMessageBox("The assembler block was not changed - check that every line is a single, valid instruction, "
                             "that at least one instruction remains, and that no line is a script-structure instruction "
                             "(rts, bra, trap #0-#2) - those have their own statement types.",
                             "Custom ASM", wxOK | wxICON_WARNING, this);
            }
        }
        e.Skip();
        return;
    }

    // Script preview rows aren't editable in place - double-clicking one opens a popup instead
    // (the linked cutscene/character's own script tree for hyperlinked rows, otherwise the
    // segment script editor), mirroring the Script Function Editor. These rows must never fall
    // through to EditItem(): besides being a no-op edit, EditItem() takes wxGTK's selection lock,
    // which asserts after any tree rebuild has re-associated the model.
    const ScriptTreeNode* node = reinterpret_cast<const ScriptTreeNode*>(e.GetItem().GetID());
    if (model && node && node->type == ScriptTreeNodeType::SCRIPT_ENTRY)
    {
        if (ScriptEntryPopup::Open(this, m_gd, model, *node))
        {
            // Both popups edit shared script data this tree displays.
            RebuildCharScriptTree();
        }
        e.Skip();
        return;
    }

    if (model && e.GetItem().IsOk())
    {
        m_ctrl_char_script->EditItem(e.GetItem(), m_ctrl_char_script->GetColumn(0));
    }
    e.Skip();
}

void EntityPropertiesWindow::OnCharScriptEditingDone(wxDataViewEvent& e)
{
    // The model only applies the committed value after this event; a script edit can change
    // function references, so rebuild the category afterwards to keep reference counts and
    // shared-function markers accurate (mirrors the Characters script editor's policy).
    if (!e.IsEditCancelled() && e.GetItem().IsOk())
    {
        CallAfter([this, generation = m_tree_generation]()
        {
            if (generation != m_tree_generation) return;
            // An edit flushed by OnClickOK commits after the dialog has closed - the data is
            // already synced, so just mark the (expensive) tree rebuild for the next open.
            if (IsShown())
            {
                RebuildCharScriptTree();
            }
            else
            {
                m_char_tree_stale = true;
            }
        });
    }
    e.Skip();
}

void EntityPropertiesWindow::RefreshDialogueNames()
{
    wxArrayString labels;
    for (unsigned int i = 0; i < m_ctrl_dialogue->GetCount(); ++i)
    {
        const std::wstring name = i < m_dialogue_map.size()
            ? m_gd->GetStringData()->GetCharacterDisplayName(m_dialogue_map[i])
            : L"???";
        labels.Add(Landstalker::StrWPrintf(L"[%02d] %ls", static_cast<int>(i), name.c_str()));
    }
    m_ctrl_dialogue->SetChoices(labels, m_ctrl_dialogue->GetSelection());
    m_ctrl_dlg_map_dialogue->SetChoices(labels, m_ctrl_dlg_map_dialogue->GetSelection());
}

void EntityPropertiesWindow::OnDialogueMapDialogueChange(wxCommandEvent& e)
{
    RefreshDialogueMapScript();
    e.Skip();
}

void EntityPropertiesWindow::OnDialogueMapScriptChange(wxCommandEvent& e)
{
    const int dialogue = m_ctrl_dlg_map_dialogue->GetSelection();
    if (dialogue < 0)
    {
        e.Skip();
        return;
    }
    const std::size_t slot = static_cast<std::size_t>(dialogue);
    const int selection = m_ctrl_dlg_map_script->GetSelection();
    if (selection == wxNOT_FOUND) return;
    if (selection == 0)
    {
        // "<None>": the mapping list is contiguous (dialogue slot = list index), so only the
        // last mapped slot can be unmapped without renumbering every later dialogue.
        if (slot >= m_dialogue_map.size())
        {
            // Already unmapped - nothing to do.
        }
        else if (slot == m_dialogue_map.size() - 1)
        {
            m_dialogue_map.pop_back();
        }
        else
        {
            wxMessageBox("Only the last mapped dialogue can be unmapped - removing an earlier "
                         "entry would renumber every later dialogue. Use the room's Dialogue "
                         "editor to restructure the mapping list.",
                         "Dialogue Mapping", wxOK | wxICON_INFORMATION, this);
            RefreshDialogueMapScript();
            e.Skip();
            return;
        }
    }
    else
    {
        if (slot > m_dialogue_map.size())
        {
            // Unreachable via the UI (the Script combo is disabled for slots past the next
            // unmapped one), but never invent gap-filling entries.
            e.Skip();
            return;
        }
        if (slot == m_dialogue_map.size())
        {
            m_dialogue_map.push_back(Landstalker::Character(0));
        }
        m_dialogue_map[slot] = static_cast<Landstalker::Character>(selection - 1);
    }
    RefreshDialogueNames();
    UpdateCharScriptTree();
    e.Skip();
}

void EntityPropertiesWindow::OnApplyBehaviourName(wxCommandEvent& e)
{
    ApplyBehaviourNameChange();
    e.Skip();
}

void EntityPropertiesWindow::OnCancelBehaviourName(wxCommandEvent& e)
{
    RevertBehaviourNameChange();
    e.Skip();
}

void EntityPropertiesWindow::OnClickOK(wxCommandEvent& /*evt*/)
{
    auto updated = m_entity;
    m_ctrl_entity_type->CommitPendingSelection();
    m_ctrl_dialogue->CommitPendingSelection();
    m_ctrl_behaviour->CommitPendingSelection();
    m_ctrl_behaviour_tab->CommitPendingSelection();
    if (m_ctrl_chest_content->IsEnabled() && m_ctrl_chest_content->CommitPendingSelection())
    {
        const int item = m_ctrl_chest_content->GetSelection();
        if (item != wxNOT_FOUND) m_chest_contents = static_cast<uint8_t>(item);
    }
    m_ctrl_dlg_map_dialogue->CommitPendingSelection();
    if (m_dialogue_map != m_dialogue_map_orig &&
        !Landstalker::RoomDialogueTable::IsValidRoomCharacterList(m_dialogue_map))
    {
        wxMessageBox("The room dialogue table can store at most 15 runs of consecutive character IDs.",
                     "Dialogue Mapping", wxOK | wxICON_ERROR, this);
        return;
    }
    updated.SetType(SelectionOr(m_ctrl_entity_type, updated.GetType()));
    updated.SetXDbl(m_ctrl_x->GetValue());
    updated.SetYDbl(m_ctrl_y->GetValue());
    updated.SetZDbl(m_ctrl_z->GetValue());
    updated.SetSpeed(m_ctrl_speed->GetValue());
    const int behaviour_selection = SelectionOr(m_ctrl_behaviour, updated.GetBehaviour());
    if (!ApplyBehaviourNameChange())
    {
        return;
    }
    // No behaviour script commit step: the embedded BehaviourScriptEditorCtrl writes each edit
    // straight into SpriteData as it is made.
    updated.SetBehaviour(behaviour_selection);
    updated.SetDialogue(SelectionOr(m_ctrl_dialogue, updated.GetDialogue()));
    updated.SetOrientation(static_cast<Landstalker::Orientation>(m_ctrl_orientation->GetSelection()));
    updated.SetPalette(m_ctrl_palette->GetSelection());
    updated.SetHostile(m_ctrl_hostile->GetValue());
    updated.SetNoRotate(m_ctrl_no_rotate->GetValue());
    updated.SetNoPickup(m_ctrl_no_pickup->GetValue());
    updated.SetHasDialogue(m_ctrl_has_dialogue->GetValue());
    updated.SetVisible(m_ctrl_visible->GetValue());
    updated.SetSolid(m_ctrl_solid->GetValue());
    updated.SetGravity(m_ctrl_has_gravity->GetValue());
    updated.SetFriction(m_ctrl_has_friction->GetValue());
    updated.SetReserved(m_ctrl_reserved->GetValue());
    updated.SetTileCopy(m_ctrl_copy_tiles->GetValue());
    updated.SetCopySource(m_ctrl_copy_source->GetValue());
    m_edits = {};
    const auto data = m_gd->GetRoomData();
    const bool was_shared = data->GetNoChestFlagForRoom(m_room);
    const bool shared = updated.IsChest() ? m_ctrl_chest_prev->GetValue() : was_shared;
    if (updated.IsChest() || m_was_chest)
    {
        auto items = data->GetChestsForRoom(m_room);
        const auto original = items;
        if (!shared)
        {
            items.resize(m_chest_count);
            if (!m_was_chest)
                items.insert(items.begin() + m_chest_id, m_chest_contents);
            else if (!updated.IsChest())
                items.erase(items.begin() + m_chest_id);
            else
                items[m_chest_id] = m_chest_contents;
        }
        if (shared != was_shared || items != original)
            m_edits.chests = EntityRoomEdits::Chests{shared, items};
    }
    if (m_dialogue_map != m_dialogue_map_orig)
        m_edits.dialogue = m_dialogue_map;
    m_entity = updated;
    EndModal(wxID_OK);
}

void EntityPropertiesWindow::EndModal(int result)
{
    // Both script editors save live. Close any floating editor before this
    // cached window can be reused for another entity, including on Escape.
    m_ctrl_behaviour_script->FinishEditing();
    CommitCharScriptEditing();
    wxDialog::EndModal(result);
}
