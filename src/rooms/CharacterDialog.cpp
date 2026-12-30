#include <rooms/RoomDialogRows.h>
#include <rooms/CharacterDialog.h>

CharacterDialog::CharacterDialog(wxWindow* parent, ImageList* imglst, uint16_t room, std::shared_ptr<Landstalker::GameData> gd)
    : wxDialog(parent, wxID_ANY, "Characters", wxDefaultPosition, { 640, 480 }, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER)
{
	const int plus_img = imglst->GetIdx("plus");
	const int minus_img = imglst->GetIdx("minus");
    wxBoxSizer* szr1 = new wxBoxSizer(wxVERTICAL);
    this->SetSizer(szr1);

    m_ctrl_list = new wxDataViewCtrl(this, wxID_ANY, wxDefaultPosition, wxSize(620, 420));
    szr1->Add(m_ctrl_list, 1, wxALL | wxEXPAND, 5);

    m_model = new RoomDialogueFlagViewModel(room, gd);
    m_model->Initialise();
    m_ctrl_list->AssociateModel(m_model);
    m_model->DecRef();
    m_model->InitControl(m_ctrl_list);

    wxBoxSizer* szr2 = new wxBoxSizer(wxHORIZONTAL);
    szr1->Add(szr2, 0, wxEXPAND, 5);
    wxBoxSizer* szr3 = new wxBoxSizer(wxHORIZONTAL);
    szr2->Add(szr3, 1, wxALL | wxEXPAND, 5);

    m_add = new wxBitmapButton(this, wxID_ADD, imglst->GetBitmap(plus_img), wxDefaultPosition, wxDLG_UNIT(this, wxSize(-1, -1)), wxBU_AUTODRAW);
    m_delete = new wxBitmapButton(this, wxID_DELETE, imglst->GetBitmap(minus_img), wxDefaultPosition, wxDLG_UNIT(this, wxSize(-1, -1)), wxBU_AUTODRAW);
    szr3->Add(m_add, 0, wxLEFT | wxALIGN_CENTER_VERTICAL, 5);
    szr3->Add(m_delete, 0, wxLEFT | wxALIGN_CENTER_VERTICAL, 5);
    
    szr2->Add(CreateStdDialogButtonSizer(wxOK | wxCANCEL), 0, wxALL, 5);
    GetSizer()->SetSizeHints(this);
    CentreOnParent();
    UpdateUI();
    m_add->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { AddRow(); });
    m_delete->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { DeleteRow(); });
    m_delete->SetToolTip("Delete character and shift subsequent dialogue indices down");
    m_ctrl_list->Bind(wxEVT_DATAVIEW_SELECTION_CHANGED, [this](wxDataViewEvent&) { UpdateUI(); });
    m_ctrl_list->Bind(wxEVT_KEY_DOWN, [this](wxKeyEvent& evt)
    {
        if (evt.HasAnyModifiers()) evt.Skip();
        else if (evt.GetKeyCode() == WXK_INSERT) AddRow();
        else if (evt.GetKeyCode() == WXK_DELETE) DeleteRow();
        else evt.Skip();
    });
}

bool CharacterDialog::TransferDataFromWindow()
{
    RoomDialogRows::Finish(m_ctrl_list);
    if (!m_model->HasChanges()) return true;
    if (!Landstalker::RoomDialogueTable::IsValidRoomCharacterList(m_model->GetData()))
    {
        wxMessageBox("A room can store at most 15 runs of consecutive character IDs.",
                     "Invalid character list", wxOK | wxICON_WARNING, this);
        return false;
    }
    m_model->CommitData();
    return true;
}

void CharacterDialog::UpdateUI()
{
    m_add->Enable(m_model->GetRowCount() < 64);
    m_delete->Enable(RoomDialogRows::Selected(m_ctrl_list, m_model) >= 0);
}

void CharacterDialog::AddRow()
{
    RoomDialogRows::Finish(m_ctrl_list);
    const auto row = m_model->GetRowCount();
    if (m_model->AddRow(row)) RoomDialogRows::Select(m_ctrl_list, m_model, row);
    UpdateUI();
}

void CharacterDialog::DeleteRow()
{
    RoomDialogRows::Finish(m_ctrl_list);
    const int row = RoomDialogRows::Selected(m_ctrl_list, m_model);
    if (row < 0 || !m_model->DeleteRow(row)) return;
    RoomDialogRows::Select(m_ctrl_list, m_model, std::min(row, static_cast<int>(m_model->GetRowCount()) - 1));
    UpdateUI();
}
