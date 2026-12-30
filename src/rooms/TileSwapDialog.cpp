#include <misc/DataViewModelAssociate.h>
#include <rooms/TileSwapDialog.h>

TileSwapDialog::TileSwapDialog(wxWindow* parent, ImageList* imglst, uint16_t room, std::shared_ptr<Landstalker::GameData> gd)
    : wxDialog(parent, wxID_ANY, "Tile Swaps", wxDefaultPosition, { 1000, 560 }),
      m_gd(gd),
      m_imglst(imglst),
      m_roomnum(room),
      m_tabs(nullptr),
      m_button_sizer(nullptr),
      m_ok(nullptr),
      m_cancel(nullptr),
      m_ctrl_add(nullptr),
      m_ctrl_delete(nullptr),
      m_ctrl_move_up(nullptr),
      m_ctrl_move_down(nullptr)
{
    const int plus_img = m_imglst->GetIdx("plus");
    const int minus_img = m_imglst->GetIdx("minus");
    const int up_img = m_imglst->GetIdx("up");
    const int down_img = m_imglst->GetIdx("down");

    wxBoxSizer* szr1 = new wxBoxSizer(wxVERTICAL);
    this->SetSizer(szr1);

    m_tabs = new wxNotebook(this, wxID_ANY, wxDefaultPosition, wxDLG_UNIT(this, wxSize(-1, -1)), wxBK_DEFAULT | wxNB_MULTILINE);

    szr1->Add(m_tabs, 1, wxALL | wxEXPAND, 5);

    AddPage(PageType::SWAPS, "Tile Swaps", new TileSwapDataViewModel(m_roomnum, m_gd));
    AddPage(PageType::DOORS, "Doors", new DoorDataViewModel(m_roomnum, m_gd));

    wxBoxSizer* szr2b = new wxBoxSizer(wxHORIZONTAL);
    szr1->Add(szr2b, 0, wxEXPAND, 5);
    wxBoxSizer* szr3 = new wxBoxSizer(wxHORIZONTAL);
    szr2b->Add(szr3, 1, wxALL | wxEXPAND, 5);

    m_ctrl_add = new wxBitmapButton(this, wxID_ADD, imglst->GetBitmap(plus_img), wxDefaultPosition, wxDLG_UNIT(this, wxSize(-1, -1)), wxBU_AUTODRAW);
    m_ctrl_delete = new wxBitmapButton(this, wxID_DELETE, imglst->GetBitmap(minus_img), wxDefaultPosition, wxDLG_UNIT(this, wxSize(-1, -1)), wxBU_AUTODRAW);
    m_ctrl_move_up = new wxBitmapButton(this, wxID_UP, imglst->GetBitmap(up_img), wxDefaultPosition, wxDLG_UNIT(this, wxSize(-1, -1)), wxBU_AUTODRAW);
    m_ctrl_move_down = new wxBitmapButton(this, wxID_DOWN, imglst->GetBitmap(down_img), wxDefaultPosition, wxDLG_UNIT(this, wxSize(-1, -1)), wxBU_AUTODRAW);
    szr3->Add(m_ctrl_add, 0, wxLEFT | wxALIGN_CENTER_VERTICAL, 5);
    szr3->Add(m_ctrl_delete, 0, wxLEFT | wxALIGN_CENTER_VERTICAL, 5);
    szr3->Add(m_ctrl_move_up, 0, wxLEFT | wxALIGN_CENTER_VERTICAL, 5);
    szr3->Add(m_ctrl_move_down, 0, wxLEFT | wxALIGN_CENTER_VERTICAL, 5);

    m_button_sizer = new wxStdDialogButtonSizer();

    szr2b->Add(m_button_sizer, 0, wxALL, 5);

    m_ok = new wxButton(this, wxID_OK, wxT(""), wxDefaultPosition, wxDLG_UNIT(this, wxSize(-1, -1)), 0);
    m_cancel = new wxButton(this, wxID_CANCEL, wxT(""), wxDefaultPosition, wxDLG_UNIT(this, wxSize(-1, -1)), 0);
    m_ok->SetDefault();
    m_button_sizer->AddButton(m_ok);
    m_button_sizer->AddButton(m_cancel);
    m_button_sizer->Realize();

    SetMinClientSize(wxSize(900, 520));
    SetSize(wxSize(1000, 560));
    GetSizer()->Fit(this);
    CentreOnParent(wxBOTH);

    for (std::size_t i = 0; i < m_tabs->GetPageCount(); ++i)
    {
        const auto* model = m_models[m_pages[i]];
        if (model->GetRowCount() > 0)
        {
            m_tabs->ChangeSelection(i);
            break;
        }
    }

    UpdateUI();

    for (auto& ctrl : m_dvc_ctrls)
    {
        ctrl.second->Bind(wxEVT_KEY_DOWN, &TileSwapDialog::OnKeyPress, this);
        ctrl.second->Bind(wxEVT_DATAVIEW_SELECTION_CHANGED, [this](wxDataViewEvent& event)
        {
            UpdateUI();
            event.Skip();
        });
    }
    m_tabs->Bind(wxEVT_NOTEBOOK_PAGE_CHANGED, [this](wxBookCtrlEvent& event)
    {
        UpdateUI();
        event.Skip();
    });
    m_ctrl_add->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { AddToCurrentList(); });
    m_ctrl_delete->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { DeleteFromCurrentList(); });
    m_ctrl_move_up->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { MoveSelected(-1); });
    m_ctrl_move_down->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { MoveSelected(1); });
}

bool TileSwapDialog::HasChanges() const
{
    return static_cast<TileSwapDataViewModel*>(m_models.at(PageType::SWAPS))->HasChanges() ||
           static_cast<DoorDataViewModel*>(m_models.at(PageType::DOORS))->HasChanges();
}

void TileSwapDialog::CommitAll()
{
    for (auto& model : m_models)
    {
        model.second->CommitData();
    }
}

void TileSwapDialog::AddToCurrentList()
{
    auto* model = m_models.at(GetSelectedTab());
    if (model->AddRow(model->GetRowCount())) SelectRow(model->GetRowCount());
}

void TileSwapDialog::DeleteFromCurrentList()
{
    auto* model = m_models.at(GetSelectedTab());
    const int row = GetLastSelected();
    if (row > 0 && model->DeleteRow(row - 1))
        SelectRow(std::min(row, static_cast<int>(model->GetRowCount())));
}

void TileSwapDialog::MoveSelected(int delta)
{
    auto* model = m_models.at(GetSelectedTab());
    const int row = GetLastSelected();
    const int target = row + delta;
    if (row > 0 && target > 0 && target <= static_cast<int>(model->GetRowCount()) &&
        model->SwapRows(row - 1, target - 1))
        SelectRow(target);
}

void TileSwapDialog::SetPage(PageType p)
{
    m_tabs->ChangeSelection(static_cast<int>(p));
    UpdateUI();
}

void TileSwapDialog::SelectRow(int row)
{
    auto* ctrl = m_dvc_ctrls[GetSelectedTab()];
    auto* model = m_models[GetSelectedTab()];
    if (row > 0 && row <= static_cast<int>(model->GetRowCount()))
    {
#ifdef __WXGTK__
        // Scroll synchronously so a subsequent deletion cannot invalidate an idle scroll.
        ctrl->Select(model->GetItem(row - 1));
        auto* path = gtk_tree_path_new_from_indices(row - 1, -1);
        gtk_tree_view_set_cursor(GTK_TREE_VIEW(ctrl->GtkGetTreeView()), path, nullptr, FALSE);
        gtk_tree_path_free(path);
#else
        const auto item = model->GetItem(row - 1);
        ctrl->SetCurrentItem(item);
        ctrl->EnsureVisible(item);
#endif
    }
    else
    {
        ctrl->UnselectAll();
    }
    UpdateUI();
}

TileSwapDialog::PageType TileSwapDialog::GetLastPage() const
{
    return GetSelectedTab();
}

int TileSwapDialog::GetLastSelected() const
{
    auto* ctrl = m_dvc_ctrls.at(GetSelectedTab());
    const auto item = ctrl->GetSelection();
    return item.IsOk() ? static_cast<int>(m_models.at(GetSelectedTab())->GetRow(item)) + 1 : 0;
}

void TileSwapDialog::UpdateUI()
{
    const auto page = GetSelectedTab();
    const int count = static_cast<int>(m_models.at(page)->GetRowCount());
    const int row = GetLastSelected();
    m_ctrl_add->Enable(page != PageType::SWAPS || count < 32);
    m_ctrl_delete->Enable(row > 0 && row <= count);
    m_ctrl_move_up->Enable(row > 1);
    m_ctrl_move_down->Enable(row > 0 && row < count);
}

TileSwapDialog::PageType TileSwapDialog::GetSelectedTab() const
{
    return m_pages[m_tabs->GetSelection()];
}

void TileSwapDialog::OnKeyPress(wxKeyEvent& evt)
{
    if (evt.GetKeyCode() == WXK_DELETE) DeleteFromCurrentList();
    else if (evt.GetKeyCode() == WXK_INSERT) AddToCurrentList();
    else if (evt.ControlDown() && evt.GetKeyCode() == WXK_UP) MoveSelected(-1);
    else if (evt.ControlDown() && evt.GetKeyCode() == WXK_DOWN) MoveSelected(1);
    else evt.Skip();
}

void TileSwapDialog::AddPage(const PageType type, const std::string& name, BaseDataViewModel* model)
{
    auto* panel = new wxPanel(m_tabs, wxID_ANY, wxDefaultPosition, wxDLG_UNIT(m_tabs, wxSize(-1, -1)), wxTAB_TRAVERSAL);
    m_tabs->AddPage(panel, name, false);
    wxBoxSizer* szr = new wxBoxSizer(wxVERTICAL);
    panel->SetSizer(szr);
    m_dvc_ctrls[type] = new wxDataViewCtrl(panel, wxID_ANY, wxDefaultPosition, wxSize(600, 400));
    szr->Add(m_dvc_ctrls[type], 1, wxALL | wxEXPAND, 5);
    m_pages.push_back(type);

    auto* ctrl = m_dvc_ctrls[type];
    m_models[type] = model;
    ctrl->AssociateModel(model);
    model->DecRef();
    model->InitControl(ctrl);
}
