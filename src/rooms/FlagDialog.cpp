#include <rooms/FlagDialog.h>
#include <rooms/RoomDialogRows.h>
FlagDialog::FlagDialog(wxWindow* parent, ImageList* imglst, uint16_t room, std::shared_ptr<Landstalker::GameData> gd)
	: wxDialog(parent, wxID_ANY, "Flags", wxDefaultPosition, {800, 480},
	           wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
	  m_gd(gd),
      m_roomnum(room)
{
	const int plus_img = imglst->GetIdx("plus");
    const int minus_img = imglst->GetIdx("minus");
    const int up_img = imglst->GetIdx("up");
    const int down_img = imglst->GetIdx("down");

    wxBoxSizer* szr1 = new wxBoxSizer(wxVERTICAL);
    this->SetSizer(szr1);

    m_tabs = new wxListbook(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLB_LEFT);
    m_tabs->SetMinSize(wxSize(650, 360));

    szr1->Add(m_tabs, 1, wxALL | wxEXPAND, 5);

    AddPage(Landstalker::FlagType::ROOM_TRANSITION, "Room Transitions", new RoomTransitionFlagViewModel(m_roomnum, m_gd));
    AddPage(Landstalker::FlagType::ENTITY_VISIBILITY, "Entity Visibility", new EntityVisibilityFlagViewModel(m_roomnum, m_gd));
    AddPage(Landstalker::FlagType::ONE_TIME_ENTITY_VISIBILITY, "One Time Entity Visibility", new OneTimeEventFlagViewModel(m_roomnum, m_gd));
    AddPage(Landstalker::FlagType::HIDE_MULTIPLE_ENTITIES, "Multiple Entity Visibility", new RoomClearFlagViewModel(m_roomnum, m_gd));
    AddPage(Landstalker::FlagType::LOCKED_DOOR, "Locked Door (Entity)", new LockedDoorFlagViewModel(m_roomnum, m_gd));
    AddPage(Landstalker::FlagType::PERMANENT_SWITCH, "Permanent Switches", new PermanentSwitchFlagViewModel(m_roomnum, m_gd));
    AddPage(Landstalker::FlagType::SACRED_TREE, "Sacred Trees", new SacredTreeFlagViewModel(m_roomnum, m_gd));
    AddPage(Landstalker::FlagType::TILESWAP, "Tile Swap Flags", new TileSwapFlagViewModel(m_roomnum, m_gd));
    AddPage(Landstalker::FlagType::LOCKED_DOOR_TILESWAP, "Locked Door (Tile Swap)", new LockedDoorTileSwapFlagViewModel(m_roomnum, m_gd));
    AddPage(Landstalker::FlagType::TREE_WARP, "Tree Warp Flag", new TreeWarpFlagViewModel(m_roomnum, m_gd));

    wxBoxSizer* szr2b = new wxBoxSizer(wxHORIZONTAL);
    szr1->Add(szr2b, 0, wxEXPAND, 5);
    wxBoxSizer* szr3 = new wxBoxSizer(wxHORIZONTAL);
    szr2b->Add(szr3, 1, wxALL | wxEXPAND, 5);

    m_ctrl_add = new wxBitmapButton(this, wxID_ADD, imglst->GetBitmap(plus_img), wxDefaultPosition, wxDefaultSize, wxBU_AUTODRAW);
    m_ctrl_delete = new wxBitmapButton(this, wxID_DELETE, imglst->GetBitmap(minus_img), wxDefaultPosition, wxDefaultSize, wxBU_AUTODRAW);
    m_ctrl_move_up = new wxBitmapButton(this, wxID_UP, imglst->GetBitmap(up_img), wxDefaultPosition, wxDefaultSize, wxBU_AUTODRAW);
    m_ctrl_move_down = new wxBitmapButton(this, wxID_DOWN, imglst->GetBitmap(down_img), wxDefaultPosition, wxDefaultSize, wxBU_AUTODRAW);
    szr3->Add(m_ctrl_add, 0, wxLEFT | wxALIGN_CENTER_VERTICAL, 5);
    szr3->Add(m_ctrl_delete, 0, wxLEFT | wxALIGN_CENTER_VERTICAL, 5);
    szr3->Add(m_ctrl_move_up, 0, wxLEFT | wxALIGN_CENTER_VERTICAL, 5);
    szr3->Add(m_ctrl_move_down, 0, wxLEFT | wxALIGN_CENTER_VERTICAL, 5);

    szr2b->Add(CreateStdDialogButtonSizer(wxOK | wxCANCEL), 0, wxALL, 5);
    SetMinClientSize(wxSize(800, 480));
    SetSize(wxSize(800, 480));
    GetSizer()->Fit(this);
    CentreOnParent(wxBOTH);

    std::size_t initial_tab = 0;
    for (std::size_t i = 0; i < m_tabs->GetPageCount(); ++i)
    {
        const auto* model = m_models[m_pages[i]];
        if (model->GetRowCount() > 0)
        {
            initial_tab = i;
            break;
        }
    }

    m_tabs->SetSelection(initial_tab);

    UpdateUI();

    for (auto& entry : m_dvc_ctrls)
    {
        entry.second->Bind(wxEVT_DATAVIEW_SELECTION_CHANGED, [this](wxDataViewEvent&) { UpdateUI(); });
        entry.second->Bind(wxEVT_KEY_DOWN, [this](wxKeyEvent& e)
        {
            const int key = e.GetKeyCode();
            if (!e.HasAnyModifiers() && key == WXK_INSERT) ChangeRows(wxID_ADD);
            else if (!e.HasAnyModifiers() && key == WXK_DELETE) ChangeRows(wxID_DELETE);
            else if (e.ControlDown() && key == WXK_UP) ChangeRows(wxID_UP);
            else if (e.ControlDown() && key == WXK_DOWN) ChangeRows(wxID_DOWN);
            else e.Skip();
        });
    }
    m_tabs->Bind(wxEVT_LISTBOOK_PAGE_CHANGED, [this](wxBookCtrlEvent& e) { UpdateUI(); e.Skip(); });
    for (auto* button : {m_ctrl_add, m_ctrl_delete, m_ctrl_move_up, m_ctrl_move_down})
        button->Bind(wxEVT_BUTTON, [this](wxCommandEvent& e) { ChangeRows(e.GetId()); });
}

void FlagDialog::AddPage(Landstalker::FlagType type, const std::string& name, RoomFlagListModel* model)
{
    auto* panel = new wxPanel(m_tabs, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxTAB_TRAVERSAL);
    m_tabs->AddPage(panel, wxString(name), false);
    wxBoxSizer* szr = new wxBoxSizer(wxVERTICAL);
    panel->SetSizer(szr);
    m_dvc_ctrls[type] = new wxDataViewCtrl(panel, wxID_ANY, wxDefaultPosition, wxDefaultSize);
    szr->Add(m_dvc_ctrls[type], 1, wxALL | wxEXPAND, 5);
    m_pages.push_back(type);

    auto* ctrl = m_dvc_ctrls[type];
    model->flag_choices = m_choices;
    m_models[type] = model;
    model->Initialise();
    ctrl->AssociateModel(model);
    model->DecRef();
    model->InitControl(ctrl);
}

Landstalker::FlagType FlagDialog::GetSelectedTab() const
{
    const int page = m_tabs->GetSelection();
    return page < 0 ? m_pages.front() : m_pages.at(page);
}

void FlagDialog::UpdateUI()
{
    using Landstalker::FlagType;
    const auto type = GetSelectedTab();
    auto* model = m_models.at(type);
    const int row = RoomDialogRows::Selected(m_dvc_ctrls.at(type), model);
    const int count = model->GetRowCount();
    const bool swaps = type == FlagType::TILESWAP || type == FlagType::LOCKED_DOOR_TILESWAP;
    m_ctrl_add->Enable((type != FlagType::TREE_WARP || !count) && (!swaps || count < 31));
    m_ctrl_delete->Enable(row >= 0);
    m_ctrl_move_up->Enable(type == FlagType::ROOM_TRANSITION && row > 0);
    m_ctrl_move_down->Enable(type == FlagType::ROOM_TRANSITION && row >= 0 && row + 1 < count);
}

void FlagDialog::ChangeRows(int action)
{
    const auto type = GetSelectedTab();
    auto* model = m_models.at(type);
    auto* ctrl = m_dvc_ctrls.at(type);
    RoomDialogRows::Finish(ctrl);
    int row = RoomDialogRows::Selected(ctrl, model);
    if (action == wxID_ADD)
    {
        if (!model->AddRow(model->GetRowCount())) return;
        row = static_cast<int>(model->GetRowCount()) - 1;
    }
    else if (row < 0) return;
    else if (action == wxID_DELETE)
    {
        if (!model->DeleteRow(row)) return;
        row = std::min(row, static_cast<int>(model->GetRowCount()) - 1);
    }
    else
    {
        const int next = row + (action == wxID_UP ? -1 : 1);
        if (type != Landstalker::FlagType::ROOM_TRANSITION || next < 0 ||
            next >= static_cast<int>(model->GetRowCount()) || !model->SwapRows(row, next)) return;
        row = next;
    }
    RoomDialogRows::Select(ctrl, model, row);
    UpdateUI();
}

bool FlagDialog::HasChanges() const
{
    for (const auto& entry : m_models)
        if (entry.second->HasChanges()) return true;
    return false;
}

bool FlagDialog::TransferDataFromWindow()
{
    for (auto& entry : m_dvc_ctrls) RoomDialogRows::Finish(entry.second);
    auto* tree = static_cast<TreeWarpFlagViewModel*>(m_models.at(Landstalker::FlagType::TREE_WARP));
    if (tree->HasChanges() && !tree->GetData().empty())
    {
        const auto partner = tree->GetData().front().room2;
        auto rooms = m_gd->GetRoomData();
        if (partner == m_roomnum || partner >= rooms->GetRoomCount() ||
            (rooms->HasTreeWarpFlag(partner) && rooms->GetTreeWarp(partner).room2 != m_roomnum))
        {
            wxMessageBox("Choose another room that is not already paired with a different tree.",
                         "Invalid tree warp", wxOK | wxICON_WARNING, this);
            return false;
        }
    }
    for (auto& entry : m_models)
        if (entry.second->HasChanges()) entry.second->CommitData();
    return true;
}
