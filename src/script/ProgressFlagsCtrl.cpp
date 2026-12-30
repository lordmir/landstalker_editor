#include <script/ProgressFlagsCtrl.h>
#include <misc/DataViewModelAssociate.h>
#include <wx/wrapsizer.h>
#include <wx/wupdlock.h>

ProgressFlagsEditorCtrl::ProgressFlagsEditorCtrl(wxWindow* parent)
	: wxPanel(parent),
	  m_model(nullptr)
{
	wxBoxSizer* vsizer = new wxBoxSizer(wxVERTICAL);
	this->SetSizer(vsizer);

	wxBoxSizer* button_sizer = new wxWrapSizer(wxHORIZONTAL, wxREMOVE_LEADING_SPACES);
	m_append_button = new wxButton(this, wxID_ANY, "Append");
	m_insert_button = new wxButton(this, wxID_ANY, "Insert");
	m_delete_button = new wxButton(this, wxID_ANY, "Delete");
	m_move_up_button = new wxButton(this, wxID_ANY, "Move Up");
	m_move_down_button = new wxButton(this, wxID_ANY, "Move Down");
	m_new_quest_button = new wxButton(this, wxID_ANY, "New Quest");
	m_delete_quest_button = new wxButton(this, wxID_ANY, "Delete Quest");
	m_append_button->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { AppendRow(); });
	m_insert_button->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { InsertRow(); });
	m_delete_button->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { DeleteRow(); });
	m_move_up_button->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { MoveRowUp(); });
	m_move_down_button->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { MoveRowDown(); });
	m_new_quest_button->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { AddQuest(); });
	m_delete_quest_button->Bind(wxEVT_BUTTON, [this](wxCommandEvent&)
	{
		if (wxMessageBox("Really delete quest?", "Confirm", wxYES_NO | wxNO_DEFAULT | wxICON_WARNING, this) == wxYES)
		{
			DeleteQuest();
		}
	});
	button_sizer->Add(m_append_button, 0, wxRIGHT, 4);
	button_sizer->Add(m_insert_button, 0, wxRIGHT, 4);
	button_sizer->Add(m_delete_button, 0, wxRIGHT, 4);
	button_sizer->Add(m_move_up_button, 0, wxRIGHT, 4);
	button_sizer->Add(m_move_down_button, 0, wxRIGHT, 4);
	button_sizer->Add(m_new_quest_button, 0, wxRIGHT, 4);
	button_sizer->Add(m_delete_quest_button, 0);
	vsizer->Add(button_sizer, 0, wxALL | wxEXPAND, 4);

	m_dvc_ctrl = new wxDataViewCtrl(this, wxID_ANY);
	vsizer->Add(m_dvc_ctrl, 1, wxALL | wxEXPAND, 5);

	m_dvc_ctrl->Bind(wxEVT_DATAVIEW_SELECTION_CHANGED, [this](wxDataViewEvent& event) {
		UpdateButtonStates();
		event.Skip();
	});
	UpdateButtonStates();
}

void ProgressFlagsEditorCtrl::SetGameData(std::shared_ptr<Landstalker::GameData> gd)
{
	ClearGameData();
	if (gd && gd->GetScriptData() && gd->GetScriptData()->HasTables() &&
	    gd->GetScriptData()->GetProgressFlagsFuncs()) m_gd = gd;
}

void ProgressFlagsEditorCtrl::ClearGameData()
{
	for (unsigned i = 0; i < m_dvc_ctrl->GetColumnCount(); ++i)
	{
		auto* renderer = m_dvc_ctrl->GetColumn(i)->GetRenderer();
		if (renderer->GetEditorCtrl()) renderer->CancelEditing();
	}
	m_model = nullptr;
	m_gd.reset();
	m_dvc_ctrl->ClearColumns();
	if (m_dvc_ctrl->GetModel()) AssociateDataViewModel(m_dvc_ctrl, nullptr);
	UpdateButtonStates();
}

void ProgressFlagsEditorCtrl::Open(int quest, int prog)
{
	if (!m_gd) return;
	if (!m_model)
	{
		wxWindowUpdateLocker lock(m_dvc_ctrl);
		m_model = new ProgressFlagsDataViewModel(m_gd);
		AssociateDataViewModel(m_dvc_ctrl, m_model);
		m_model->DecRef();
		m_model->InitControl(m_dvc_ctrl);
	}
	int row = m_model->GetRowFromQuestProgress(quest, prog < 0 ? 0 : prog);
	if (row < 0) row = SelectedRow();
	SelectRow(std::max(row, 0));
}

void ProgressFlagsEditorCtrl::ImportYaml(const std::string& yaml)
{
	if (!m_model) return;
	const auto [quest, step] = m_model->GetQuestProgressFromRow(SelectedRow());
	m_model->ImportYaml(yaml);
	SelectRow(std::max(0, m_model->GetRowFromQuestProgress(quest, step)));
}

void ProgressFlagsEditorCtrl::CommitPendingEdits()
{
	if (!m_model) return;
	for (unsigned i = 0; i < m_dvc_ctrl->GetColumnCount(); ++i)
	{
		auto* renderer = m_dvc_ctrl->GetColumn(i)->GetRenderer();
		if (renderer->GetEditorCtrl()) renderer->FinishEditing();
	}
}

int ProgressFlagsEditorCtrl::SelectedRow() const
{
	if (!m_model || !m_dvc_ctrl->HasSelection()) return -1;
	const auto row = m_model->GetRow(m_dvc_ctrl->GetSelection());
	return row < m_model->GetCount() ? static_cast<int>(row) : -1;
}

void ProgressFlagsEditorCtrl::SelectRow(int row)
{
	if (m_model && m_model->GetCount() && row >= 0)
	{
		row = std::min(row, static_cast<int>(m_model->GetCount()) - 1);
#ifdef __WXGTK__
		// GTK's EnsureVisible schedules a scroll that can outlive a deleted row.
		auto* path = gtk_tree_path_new_from_indices(row, -1);
		gtk_tree_view_set_cursor(GTK_TREE_VIEW(m_dvc_ctrl->GtkGetTreeView()), path, nullptr, FALSE);
		gtk_tree_path_free(path);
#else
		const auto item = m_model->GetItem(row);
		m_dvc_ctrl->SetCurrentItem(item);
		m_dvc_ctrl->Select(item);
		m_dvc_ctrl->EnsureVisible(item);
#endif
	}
	UpdateButtonStates();
}

void ProgressFlagsEditorCtrl::AddQuest()
{
	CommitPendingEdits();
	if (!m_model) return;
	const int quest = m_model->GetNextFreeQuest();
	if (m_model->AddQuest()) SelectRow(m_model->GetRowFromQuestProgress(quest, 0));
}

void ProgressFlagsEditorCtrl::DeleteQuest()
{
	CommitPendingEdits();
	const int row = SelectedRow();
	if (row < 0) return;
	const int first = row - m_model->GetQuestProgressFromRow(row).second;
	if (m_model->DeleteQuest(row)) SelectRow(first);
}

void ProgressFlagsEditorCtrl::AppendRow()
{
	CommitPendingEdits();
	const int row = SelectedRow();
	if (row < 0) return;
	const auto [quest, step] = m_model->GetQuestProgressFromRow(row);
	if (m_model->AppendRow(row)) SelectRow(row - step + m_model->GetTotalProgressInQuest(quest) - 1);
}

void ProgressFlagsEditorCtrl::InsertRow()
{
	CommitPendingEdits();
	const int row = SelectedRow();
	if (row >= 0 && m_model->AddRow(row)) SelectRow(row);
}

void ProgressFlagsEditorCtrl::DeleteRow()
{
	CommitPendingEdits();
	const int row = SelectedRow();
	if (row >= 0 && m_model->DeleteRow(row)) SelectRow(row);
}

void ProgressFlagsEditorCtrl::MoveRowUp()
{
	CommitPendingEdits();
	const int row = SelectedRow();
	if (row > 0 && m_model->SwapRows(row, row - 1)) SelectRow(row - 1);
}

void ProgressFlagsEditorCtrl::MoveRowDown()
{
	CommitPendingEdits();
	const int row = SelectedRow();
	if (row >= 0 && m_model->SwapRows(row, row + 1)) SelectRow(row + 1);
}

void ProgressFlagsEditorCtrl::UpdateButtonStates()
{
	const int row = SelectedRow();
	const auto [quest, step] = row >= 0 ? m_model->GetQuestProgressFromRow(row) : std::make_pair(-1, -1);
	const int count = quest >= 0 ? m_model->GetTotalProgressInQuest(quest) : 0;
	const bool can_add = count > 0 && count < Landstalker::ProgressFlags::MAX_PROGRESS;
	m_append_button->Enable(can_add);
	m_insert_button->Enable(can_add);
	m_delete_button->Enable(count > 0 && m_model->GetCount() > 1);
	m_move_up_button->Enable(step > 0);
	m_move_down_button->Enable(step >= 0 && step + 1 < count);
	m_new_quest_button->Enable(m_model && m_model->GetNextFreeQuest() >= 0);
	m_delete_quest_button->Enable(count > 0 && m_model->GetTotalQuests() > 1);
}
