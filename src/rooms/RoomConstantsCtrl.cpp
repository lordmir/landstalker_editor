#include <rooms/RoomConstantsCtrl.h>
#include <misc/DataViewModelAssociate.h>
#include <wx/wupdlock.h>

RoomConstantsEditorCtrl::RoomConstantsEditorCtrl(wxWindow* parent, ImageList* imglst)
	: wxPanel(parent),
	  m_model(nullptr)
{
	const int plus_img = imglst->GetIdx("plus");
	const int minus_img = imglst->GetIdx("minus");

	wxBoxSizer* vsizer = new wxBoxSizer(wxVERTICAL);
	this->SetSizer(vsizer);

	m_dvc_ctrl = new wxDataViewCtrl(this, wxID_ANY);
	vsizer->Add(m_dvc_ctrl, 1, wxALL | wxEXPAND, 5);

	wxBoxSizer* btnsizer = new wxBoxSizer(wxHORIZONTAL);
	vsizer->Add(btnsizer, 0, wxEXPAND, 5);
	m_ctrl_add = new wxBitmapButton(this, wxID_ADD, imglst->GetBitmap(plus_img), wxDefaultPosition, wxDefaultSize, wxBU_AUTODRAW);
	m_ctrl_delete = new wxBitmapButton(this, wxID_DELETE, imglst->GetBitmap(minus_img), wxDefaultPosition, wxDefaultSize, wxBU_AUTODRAW);
	m_ctrl_add->SetToolTip(_("Add a new room constant"));
	m_ctrl_delete->SetToolTip(_("Delete the selected room constant"));
	btnsizer->Add(m_ctrl_add, 0, wxLEFT | wxBOTTOM | wxALIGN_CENTER_VERTICAL, 5);
	btnsizer->Add(m_ctrl_delete, 0, wxLEFT | wxBOTTOM | wxALIGN_CENTER_VERTICAL, 5);

	GetSizer()->Fit(this);

	m_ctrl_add->Bind(wxEVT_BUTTON, &RoomConstantsEditorCtrl::OnAdd, this);
	m_ctrl_delete->Bind(wxEVT_BUTTON, &RoomConstantsEditorCtrl::OnDelete, this);
	m_dvc_ctrl->Bind(wxEVT_DATAVIEW_SELECTION_CHANGED, &RoomConstantsEditorCtrl::OnSelectionChange, this);
	UpdateUI();
}

void RoomConstantsEditorCtrl::SetGameData(std::shared_ptr<Landstalker::GameData> gd)
{
	ClearGameData();
	if (!gd || !gd->GetRoomData()) return;
	m_gd = gd;
	m_model = new RoomConstantsDataViewModel(gd);
	AssociateDataViewModel(m_dvc_ctrl, m_model);
	m_model->DecRef();
	m_model->InitControl(m_dvc_ctrl);
	UpdateUI();
}

void RoomConstantsEditorCtrl::ClearGameData()
{
	if (!m_model) return;
	m_gd.reset();
	m_model = nullptr;
	m_dvc_ctrl->ClearColumns();
	AssociateDataViewModel(m_dvc_ctrl, nullptr);
	UpdateUI();
}

void RoomConstantsEditorCtrl::Open(int row)
{
	if (!m_model || row < 0 || static_cast<unsigned>(row) >= m_model->GetCount()) return;
#ifdef __WXGTK__
	// EnsureVisible queues a second scroll that can outlive the model.
	auto* path = gtk_tree_path_new_from_indices(row, -1);
	gtk_tree_view_set_cursor(GTK_TREE_VIEW(m_dvc_ctrl->GtkGetTreeView()), path, nullptr, FALSE);
	gtk_tree_path_free(path);
#else
	const auto item = m_model->GetItem(row);
	m_dvc_ctrl->SetCurrentItem(item);
	m_dvc_ctrl->Select(item);
	m_dvc_ctrl->EnsureVisible(item);
#endif
	UpdateUI();
}

void RoomConstantsEditorCtrl::CommitPendingEdits()
{
	for (unsigned i = 0; i < m_dvc_ctrl->GetColumnCount(); ++i)
	{
		auto* renderer = m_dvc_ctrl->GetColumn(i)->GetRenderer();
		if (renderer->GetEditorCtrl()) renderer->FinishEditing();
	}
}

void RoomConstantsEditorCtrl::RefreshData()
{
	if (m_model)
	{
		// The room list may have grown since the page was last shown, so rebuild the
		// choices rather than just resetting the row count.
		CommitPendingEdits();
		wxWindowUpdateLocker lock(m_dvc_ctrl);
		const auto selected = m_dvc_ctrl->HasSelection()
			? m_model->GetRowName(m_model->GetRow(m_dvc_ctrl->GetSelection())) : std::string();
		const auto previous = m_model->GetColumnChoices(1);
		m_model->Initialise();
		if (previous != m_model->GetColumnChoices(1))
		{
			// LookupDataViewRenderer owns a copy of the choices.
			m_dvc_ctrl->ClearColumns();
			m_model->InitControl(m_dvc_ctrl);
		}
		// Sorting by room number may have moved the selected constant.
		if (!selected.empty())
		{
			for (unsigned row = 0; row < m_model->GetRowCount(); ++row)
			{
				if (m_model->GetRowName(row) == selected)
				{
					Open(row);
					break;
				}
			}
		}
		UpdateUI();
	}
}

void RoomConstantsEditorCtrl::UpdateUI()
{
	const bool has_data = m_gd != nullptr && m_model != nullptr;
	m_ctrl_add->Enable(has_data && m_gd->GetRoomData()->GetRoomCount() > 0);
	m_ctrl_delete->Enable(has_data && m_dvc_ctrl->HasSelection());
}

void RoomConstantsEditorCtrl::OnAdd(wxCommandEvent& evt)
{
	CommitPendingEdits();
	if (!m_model) return;
	const auto row = m_model->GetRowCount();
	if (m_model->AddRow(row)) Open(row);
	evt.Skip();
}

void RoomConstantsEditorCtrl::OnDelete(wxCommandEvent& evt)
{
	CommitPendingEdits();
	if (!m_model || !m_dvc_ctrl->HasSelection()) return;
	const auto row = m_model->GetRow(m_dvc_ctrl->GetSelection());
	if (m_model->DeleteRow(row))
	{
		const auto count = m_model->GetRowCount();
		if (count) Open(std::min(row, count - 1));
		UpdateUI();
	}
	evt.Skip();
}

void RoomConstantsEditorCtrl::OnSelectionChange(wxDataViewEvent& evt)
{
	UpdateUI();
	evt.Skip();
}
