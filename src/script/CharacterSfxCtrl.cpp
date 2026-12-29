#include <script/CharacterSfxCtrl.h>
#include <misc/DataViewModelAssociate.h>

CharacterSfxEditorCtrl::CharacterSfxEditorCtrl(wxWindow* parent)
	: wxPanel(parent),
	  m_model(nullptr)
{
	wxBoxSizer* hsizer = new wxBoxSizer(wxHORIZONTAL);
	this->SetSizer(hsizer);

	m_dvc_ctrl = new wxDataViewCtrl(this, wxID_ANY);
	hsizer->Add(m_dvc_ctrl, 1, wxALL | wxEXPAND, 5);

	GetSizer()->Fit(this);
}

void CharacterSfxEditorCtrl::SetGameData(std::shared_ptr<Landstalker::GameData> gd)
{
	ClearGameData();
	if (!gd) return;
	m_model = new CharacterSfxDataViewModel(gd);
	AssociateDataViewModel(m_dvc_ctrl, m_model);
	m_model->DecRef();
	m_model->InitControl(m_dvc_ctrl);
}

void CharacterSfxEditorCtrl::ClearGameData()
{
	if (!m_model) return;
	m_dvc_ctrl->ClearColumns();
	m_model = nullptr;
	AssociateDataViewModel(m_dvc_ctrl, nullptr);
}

void CharacterSfxEditorCtrl::Open(int row)
{
	if (!m_model) return;
	if (m_model->GetCount() != m_model->GetRowCount()) RefreshData();
	if (row < 0 || static_cast<unsigned>(row) >= m_model->GetCount()) return;
#ifdef __WXGTK__
	// wxGTK's EnsureVisible queues a second scroll at idle, even if the row or
	// model has been removed by then. Moving the native cursor scrolls and selects
	// synchronously and also keeps keyboard navigation on the new row.
	auto* path = gtk_tree_path_new_from_indices(row, -1);
	gtk_tree_view_set_cursor(GTK_TREE_VIEW(m_dvc_ctrl->GtkGetTreeView()), path, nullptr, FALSE);
	gtk_tree_path_free(path);
#else
	const auto item = m_model->GetItem(row);
	m_dvc_ctrl->SetCurrentItem(item);
	m_dvc_ctrl->EnsureVisible(item);
#endif
}

void CharacterSfxEditorCtrl::RefreshData()
{
	if (m_model) m_model->Reset(m_model->GetRowCount());
}
