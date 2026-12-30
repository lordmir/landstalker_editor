#include <wx/wupdlock.h>
#include <rooms/RoomActionsEditorFrame.h>

#include <wx/listctrl.h>
#include <wx/button.h>
#include <wx/panel.h>
#include <wx/sizer.h>
#include <wx/splitter.h>
#include <wx/wrapsizer.h>
#include <wx/msgdlg.h>

#include <landstalker/main/ScriptData.h>
#include <landstalker/script/RoomActionTable.h>
#include <rooms/RoomActionAddDialog.h>
#include <rooms/RoomActionDisplay.h>
#include <script/CutsceneCodeEditor.h>

namespace
{
	enum { ID_ADD = wxID_HIGHEST + 1, ID_REMOVE };

	std::shared_ptr<Landstalker::RoomActionTable> GetTable(const std::shared_ptr<Landstalker::GameData>& gd)
	{
		if (!gd || !gd->GetScriptData())
		{
			return nullptr;
		}
		auto t = gd->GetScriptData()->GetRoomActions();
		return (t && t->IsValid()) ? t : nullptr;
	}
}

RoomActionsEditorFrame::RoomActionsEditorFrame(wxWindow* parent, ImageList* imglst)
	: EditorFrame(parent, wxID_ANY, imglst)
{
	m_mgr.SetManagedWindow(this);
	BuildUI();
	m_mgr.Update();
}

RoomActionsEditorFrame::~RoomActionsEditorFrame()
{
	m_mgr.UnInit();
}

void RoomActionsEditorFrame::BuildUI()
{
	auto* splitter = new wxSplitterWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize,
		wxSP_LIVE_UPDATE | wxSP_3D);
	splitter->SetMinimumPaneSize(240);

	auto* left = new wxPanel(splitter, wxID_ANY);
	auto* left_sizer = new wxBoxSizer(wxVERTICAL);
	m_list = new wxListCtrl(left, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL);
	m_list->InsertColumn(0, "Action", wxLIST_FORMAT_LEFT, 130);
	m_list->InsertColumn(1, "Type", wxLIST_FORMAT_LEFT, FromDIP(130));
	m_list->InsertColumn(2, "Key", wxLIST_FORMAT_LEFT, 200);
	left_sizer->Add(m_list, 1, wxEXPAND);

	auto* btns = new wxWrapSizer(wxHORIZONTAL, wxREMOVE_LEADING_SPACES);
	m_add = new wxButton(left, ID_ADD, "Add");
	m_remove = new wxButton(left, ID_REMOVE, "Remove");
	btns->Add(m_add, 0, wxALL, 2);
	btns->Add(m_remove, 0, wxALL, 2);
	left_sizer->Add(btns, 0, wxEXPAND);
	left->SetSizer(left_sizer);

	auto* right = new wxPanel(splitter, wxID_ANY);
	auto* right_sizer = new wxBoxSizer(wxVERTICAL);
	m_code = new CutsceneCodeEditor(right, wxID_ANY);
	right_sizer->Add(m_code, 1, wxEXPAND);
	right->SetSizer(right_sizer);

	splitter->SplitVertically(left, right, 560);
	m_mgr.AddPane(splitter, wxAuiPaneInfo().CenterPane());

	Bind(wxEVT_SHOW, [this](wxShowEvent& event) {
		if (!event.IsShown()) CommitCurrentEdit();
		event.Skip();
	});
	m_list->Bind(wxEVT_LIST_ITEM_DESELECTED, [this](wxListEvent& event) {
		UpdateButtons();
		event.Skip();
	});
	m_list->Bind(wxEVT_LIST_ITEM_SELECTED, &RoomActionsEditorFrame::OnRowSelected, this);
	m_add->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnAdd(); });
	m_remove->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnRemove(); });
}

bool RoomActionsEditorFrame::Open(const std::string& select_label)
{
	if (!GetTable(m_gd))
	{
		return false;
	}
	CommitCurrentEdit();
	RefreshList();
	SelectLabel(select_label);
	return true;
}

void RoomActionsEditorFrame::SelectLabel(const std::string& label)
{
	const auto it = std::find(m_labels.begin(), m_labels.end(), label);
	const long row = it == m_labels.end() ? 0 : static_cast<long>(it - m_labels.begin());
	if (row < m_list->GetItemCount())
	{
		m_list->SetItemState(row, wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED,
			wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED);
		m_list->EnsureVisible(row);
	}
}

void RoomActionsEditorFrame::SetGameData(std::shared_ptr<Landstalker::GameData> gd)
{
	CommitCurrentEdit();
	m_gd = gd;
	if (m_code)
	{
		m_code->SetGameData(gd);
	}
	RefreshList();
}

void RoomActionsEditorFrame::ClearGameData()
{
	CommitCurrentEdit();
	m_gd.reset();
	m_current_row = -1;
	m_current_label.clear();
	m_labels.clear();
	if (m_list) m_list->DeleteAllItems();
	if (m_code) { m_code->SetGameData(nullptr); m_code->ClearAsm(); }
	UpdateButtons();
}

void RoomActionsEditorFrame::RefreshList()
{
	if (!m_list) return;
	wxWindowUpdateLocker lock(m_list);
	m_current_row = -1;
	m_current_label.clear();
	m_labels.clear();
	m_list->DeleteAllItems();
	if (m_code) m_code->ClearAsm();
	auto table = GetTable(m_gd);
	if (!table) { UpdateButtons(); return; }
	for (std::size_t i = 0; i < table->GetBranches().size(); ++i)
	{
		const auto& branch = table->GetBranches()[i];
		if (branch.is_boilerplate) continue;
		const long row = m_list->InsertItem(m_list->GetItemCount(), RoomActionDisplay::ActionName(static_cast<int>(i)));
		m_labels.push_back(branch.label);
		m_list->SetItem(row, 1, RoomActionDisplay::KeyType(branch));
		m_list->SetItem(row, 2, RoomActionDisplay::KeyName(branch, m_gd));
	}
	UpdateButtons();
}

void RoomActionsEditorFrame::ShowRow(long row)
{
	auto table = GetTable(m_gd);
	if (!table || row < 0 || row >= static_cast<long>(m_labels.size())) return;
	const auto* branch = table->FindByLabel(m_labels[row]);
	if (!branch) return;
	m_current_row = row;
	m_current_label = branch->label;
	m_code->LoadAsm(branch->body, true);
}

void RoomActionsEditorFrame::CommitCurrentEdit()
{
	if (m_current_label.empty() || !m_code || !m_code->IsDirty()) return;
	auto table = GetTable(m_gd);
	if (table && table->SetBody(m_current_label, m_code->GetAsm())) m_code->MarkClean();
}

void RoomActionsEditorFrame::CommitPendingEdits()
{
	CommitCurrentEdit();
}

long RoomActionsEditorFrame::SelectedRow() const
{
	return m_list ? m_list->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED) : -1;
}

void RoomActionsEditorFrame::UpdateButtons()
{
	auto table = GetTable(m_gd);
	const long sel = SelectedRow();
	bool removable = false;
	if (table && sel >= 0 && sel < static_cast<long>(m_labels.size()))
	{
		removable = table->IsRemovable(m_labels[sel]);
	}
	if (m_add) m_add->Enable(table != nullptr);
	if (m_remove) m_remove->Enable(removable);
}

void RoomActionsEditorFrame::OnAdd()
{
	auto table = GetTable(m_gd);
	if (!table) return;
	RoomActionAddDialog dlg(this, m_gd);
	if (dlg.ShowModal() != wxID_OK) return;
	CommitCurrentEdit();
	const auto label = dlg.AddTo(*table);
	if (!label)
	{
		wxMessageBox("Could not add the room action.", "Add Room Action", wxOK | wxICON_ERROR, this);
		return;
	}
	RefreshList();
	SelectLabel(*label);
}

void RoomActionsEditorFrame::OnRemove()
{
	auto table = GetTable(m_gd);
	const long sel = SelectedRow();
	if (!table || sel < 0 || sel >= static_cast<long>(m_labels.size())) return;
	const std::string label = m_labels[sel];
	if (wxMessageBox("Remove this room action?\n\nThe preceding branch will skip straight past it.",
		"Remove Room Action", wxYES_NO | wxICON_QUESTION, this) != wxYES)
	{
		return;
	}
	CommitCurrentEdit();
	if (!table->RemoveBranch(label))
	{
		wxMessageBox("This branch cannot be removed automatically.", "Remove Room Action",
			wxOK | wxICON_ERROR, this);
		return;
	}
	RefreshList();
	const long reselect = std::min<long>(sel, m_list->GetItemCount() - 1);
	if (reselect >= 0)
	{
		m_list->SetItemState(reselect, wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED,
			wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED);
	}
}

void RoomActionsEditorFrame::OnRowSelected(wxListEvent& evt)
{
	if (evt.GetIndex() != SelectedRow()) return;
	if (evt.GetIndex() == m_current_row)
	{
		UpdateButtons();
		return;
	}
	CommitCurrentEdit();
	ShowRow(evt.GetIndex());
	UpdateButtons();
}
