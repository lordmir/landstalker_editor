#include <rooms/RoomDialogRows.h>
#include <rooms/ChestDialog.h>

ChestDialog::ChestDialog(wxWindow* parent, uint16_t room, std::shared_ptr<Landstalker::GameData> gd)
    : wxDialog(parent, wxID_ANY, "Chests", wxDefaultPosition, { 640, 480 }, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER)
{
	wxBoxSizer* szr1 = new wxBoxSizer(wxVERTICAL);
	this->SetSizer(szr1);

    m_ctrl_chests_enabled = new wxCheckBox(this, wxID_ANY, "Chests Enabled");
    m_ctrl_chest_list = new wxDataViewCtrl(this, wxID_ANY, wxDefaultPosition, wxSize(620, 420));
    szr1->Add(m_ctrl_chests_enabled, 0, wxALL, 5);
    szr1->Add(m_ctrl_chest_list, 1, wxALL | wxEXPAND, 5);

    m_model = new ChestFlagViewModel(room, gd);
    m_model->Initialise();
    m_ctrl_chest_list->AssociateModel(m_model);
    m_model->DecRef();
    m_model->InitControl(m_ctrl_chest_list);

    szr1->Add(CreateStdDialogButtonSizer(wxOK | wxCANCEL), 0, wxALL | wxALIGN_RIGHT, 5);
    GetSizer()->SetSizeHints(this);
    CentreOnParent();
    UpdateUI();
    m_ctrl_chests_enabled->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&)
    {
        RoomDialogRows::Finish(m_ctrl_chest_list);
        m_model->SetChestSetFlag(m_ctrl_chests_enabled->GetValue());
        UpdateUI();
    });
}

bool ChestDialog::TransferDataFromWindow()
{
    RoomDialogRows::Finish(m_ctrl_chest_list);
    m_model->CommitData();
    return true;
}

void ChestDialog::UpdateUI()
{
    m_ctrl_chests_enabled->SetValue(m_model->GetChestSetFlag());
    m_ctrl_chest_list->Enable(m_model->GetChestSetFlag());
}
