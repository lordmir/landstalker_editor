#include <behaviours/BehaviourScriptEditorCtrl.h>

#include <algorithm>
#include <wx/wupdlock.h>
#include <optional>
#include <variant>

#include <misc/DataViewModelAssociate.h>
#include <misc/InputScriptDialog.h>
#include <script/CutsceneEditorDialog.h>
#include <script/TriggerActionEditorDialog.h>

using namespace Landstalker;

namespace
{
enum
{
	ID_CTX_ADD_ABOVE = wxID_HIGHEST + 700,
	ID_CTX_ADD_BELOW,
	ID_CTX_DELETE,
	ID_CTX_MOVE_UP,
	ID_CTX_MOVE_DOWN,
	ID_CTX_EDIT,
	ID_CTX_OPEN_CUTSCENE,
	ID_CTX_OPEN_PLAYBACK,
	ID_CTX_OPEN_TRIGGER
};

// If the command starts a cutscene, the cutscene index it plays (the dialogueactions handler slot);
// otherwise nullopt. HIGH_CUTSCENE values are already decoded to the full index (+256).
std::optional<int> CutsceneIndexOf(const Behaviours::Command& cmd)
{
	if (cmd.command != Behaviours::CommandType::START_LO_CUTSCENE
		&& cmd.command != Behaviours::CommandType::START_HI_CUTSCENE)
	{
		return std::nullopt;
	}
	for (const auto& p : cmd.params)
	{
		const Behaviours::ParamType type = std::get<2>(p);
		if (type == Behaviours::ParamType::LOW_CUTSCENE || type == Behaviours::ParamType::HIGH_CUTSCENE)
		{
			const auto& val = std::get<1>(p);
			if (std::holds_alternative<int>(val))
			{
				return std::get<int>(val);
			}
		}
	}
	return std::nullopt;
}

// If the command waits on a condition (WaitForCondition), the trigger-action index it waits on
// (the TA_xx handler slot); otherwise nullopt.
std::optional<int> TriggerIndexOf(const Behaviours::Command& cmd)
{
	if (cmd.command != Behaviours::CommandType::WAIT_FOR_CONDITION)
	{
		return std::nullopt;
	}
	for (const auto& p : cmd.params)
	{
		const auto& val = std::get<1>(p);
		if (std::holds_alternative<int>(val))
		{
			return std::get<int>(val);
		}
	}
	return std::nullopt;
}

// If the command plays an input script (PlaybackInput), the input-sequence index it plays.
std::optional<int> PlaybackIndexOf(const Behaviours::Command& cmd)
{
	if (cmd.command != Behaviours::CommandType::PLAYBACK_INPUT)
	{
		return std::nullopt;
	}
	for (const auto& p : cmd.params)
	{
		const auto& val = std::get<1>(p);
		if (std::holds_alternative<int>(val))
		{
			return std::get<int>(val);
		}
	}
	return std::nullopt;
}
}

wxBEGIN_EVENT_TABLE(BehaviourScriptEditorCtrl, wxPanel)
EVT_DATAVIEW_SELECTION_CHANGED(wxID_ANY, BehaviourScriptEditorCtrl::OnSelectionChange)
EVT_DATAVIEW_ITEM_CONTEXT_MENU(wxID_ANY, BehaviourScriptEditorCtrl::OnContextMenu)
wxEND_EVENT_TABLE()

BehaviourScriptEditorCtrl::BehaviourScriptEditorCtrl(wxWindow* parent)
	: wxPanel(parent),
	  m_model(nullptr),
	  m_behaviour_script(-1)
{
	wxBoxSizer* vsizer = new wxBoxSizer(wxVERTICAL);
	this->SetSizer(vsizer);

	wxBoxSizer* hsizer = new wxBoxSizer(wxHORIZONTAL);
	vsizer->Add(hsizer, 0, wxALL, 0);

	m_append_button = new wxButton(this, wxID_ANY, "Append");
	m_insert_button = new wxButton(this, wxID_ANY, "Insert");
	m_delete_button = new wxButton(this, wxID_ANY, "Delete");
	m_move_up_button = new wxButton(this, wxID_ANY, "Move Up");
	m_move_down_button = new wxButton(this, wxID_ANY, "Move Down");
	m_append_button->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { AppendRow(); });
	m_insert_button->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { InsertRow(); });
	m_delete_button->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { DeleteRow(); });
	m_move_up_button->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { MoveRowUp(); });
	m_move_down_button->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { MoveRowDown(); });
	hsizer->Add(m_append_button, 0, wxALL | wxALIGN_CENTER_VERTICAL, 4);
	hsizer->Add(m_insert_button, 0, wxALL | wxALIGN_CENTER_VERTICAL, 4);
	hsizer->Add(m_delete_button, 0, wxALL | wxALIGN_CENTER_VERTICAL, 4);
	hsizer->Add(m_move_up_button, 0, wxALL | wxALIGN_CENTER_VERTICAL, 4);
	hsizer->Add(m_move_down_button, 0, wxALL | wxALIGN_CENTER_VERTICAL, 4);

	m_status = new wxStaticText(this, wxID_ANY, wxEmptyString);
	m_status->SetForegroundColour(wxColour(160, 64, 0));
	vsizer->Add(m_status, 0, wxLEFT | wxRIGHT | wxEXPAND, 6);
	m_status->Hide();

	m_dvc_ctrl = new wxDataViewCtrl(this, wxID_ANY);
	vsizer->Add(m_dvc_ctrl, 1, wxALL | wxEXPAND, 5);

	// wxDataViewColumn has no "fill remaining width" mode - a width of -1 is just the default
	// (~80px), and a large SetMinWidth() only looks right when the control happens to be that
	// wide (it forces a horizontal scrollbar when narrower, e.g. in the Entity Properties tab).
	// Instead, keep the last (Command) column sized to whatever space is left after the Index
	// column, re-applied whenever the control is resized.
	m_dvc_ctrl->Bind(wxEVT_SIZE, [this](wxSizeEvent& e)
	{
		FitCommandColumn();
		e.Skip();
	});

	// Panel accelerators also fire inside spin controls and editable lookup fields.
	m_dvc_ctrl->Bind(wxEVT_CHAR_HOOK, [this](wxKeyEvent& e)
	{
		if (!EditingRenderer())
		{
			const int key = e.GetKeyCode();
			if (e.GetModifiers() == wxMOD_NONE && key == WXK_INSERT) return InsertRow();
			if (e.GetModifiers() == wxMOD_NONE && key == WXK_DELETE) return DeleteRow();
			if (e.GetModifiers() == wxMOD_CONTROL && key == WXK_UP) return MoveRowUp();
			if (e.GetModifiers() == wxMOD_CONTROL && key == WXK_DOWN) return MoveRowDown();
		}
		e.Skip();
	});

	GetSizer()->Fit(this);
	RecreateModel();
}

wxDataViewRenderer* BehaviourScriptEditorCtrl::EditingRenderer() const
{
	if (m_dvc_ctrl->GetColumnCount() < 2) return nullptr;
	auto* renderer = m_dvc_ctrl->GetColumn(1)->GetRenderer();
	return renderer->GetEditorCtrl() ? renderer : nullptr;
}

void BehaviourScriptEditorCtrl::SetGameData(std::shared_ptr<GameData> gd)
{
	if (gd == m_gd) return;
	m_behaviour_script = -1;
	m_gd = gd;
	RecreateModel();
}

void BehaviourScriptEditorCtrl::ClearGameData()
{
	m_gd = nullptr;
	m_behaviour_script = -1;
	RecreateModel();
}

void BehaviourScriptEditorCtrl::Open(int id)
{
	if (id < -1 || id >= Behaviours::MAX_SCRIPTS) return;
	m_behaviour_script = id;
	RecreateModel();
}

int BehaviourScriptEditorCtrl::GetOpenScriptId() const
{
	return m_behaviour_script;
}

void BehaviourScriptEditorCtrl::FitCommandColumn()
{
	if (m_dvc_ctrl->GetColumnCount() < 2)
	{
		return;
	}
	wxDataViewColumn* index_col = m_dvc_ctrl->GetColumn(0);
	wxDataViewColumn* command_col = m_dvc_ctrl->GetColumn(1);
	// Client width minus the Index column and a small margin for the (possible) vertical
	// scrollbar, floored so the command content never collapses when the control is tiny.
	const int avail = m_dvc_ctrl->GetClientSize().GetWidth() - index_col->GetWidth() - 4;
	const int width = std::max(avail, 200);
	if (command_col->GetWidth() != width)
	{
		command_col->SetWidth(width);
	}
}

void BehaviourScriptEditorCtrl::RecreateModel()
{
	// Freeze both this panel and the dataview explicitly - see ScriptEditorCtrl::SetGameData()'s
	// comment for why freezing just the parent isn't enough on every platform.
	wxWindowUpdateLocker panel_lock(this);
	wxWindowUpdateLocker view_lock(m_dvc_ctrl);
	if (auto* renderer = EditingRenderer()) renderer->CancelEditing();
	if (m_model) m_model->SetChangeHandler({});
	m_model = nullptr;
	m_dvc_ctrl->ClearColumns();
	AssociateDataViewModel(m_dvc_ctrl, nullptr);
	if (m_gd && m_behaviour_script >= 0)
	{
		m_model = new BehaviourScriptDataViewModel(m_gd, m_behaviour_script);
		if (!m_model->GetError().empty())
		{
			// Nothing to edit (SpriteData has no such script): say why rather than offering an
			// empty list whose edits could not be stored.
			m_status->SetLabelText(wxString::FromUTF8(m_model->GetError()));
			m_model->DecRef();
			m_model = nullptr;
		}
		else
		{
			AssociateDataViewModel(m_dvc_ctrl, m_model);
			m_model->DecRef();
			m_model->InitControl(m_dvc_ctrl);
			m_model->SetChangeHandler([this]() { UpdateStatus(); });
			m_dvc_ctrl->SetSelections({});
			// InitControl re-created the columns; size the Command column to the current width.
			FitCommandColumn();
		}
	}
	UpdateButtonStates();
	UpdateStatus();
}

void BehaviourScriptEditorCtrl::AppendRow()
{
	if (m_model) AddRowAt(m_model->GetRowCount(), false);
}

void BehaviourScriptEditorCtrl::InsertRow()
{
	if (m_model) AddRowAt(IsRowSelected() ? RowFromItem(m_dvc_ctrl->GetSelection()) : 0, false);
}

void BehaviourScriptEditorCtrl::DeleteRow()
{
	if (m_model && IsRowSelected())
	{
		DeleteRowAt(RowFromItem(m_dvc_ctrl->GetSelection()));
	}
}

void BehaviourScriptEditorCtrl::MoveRowUp()
{
	if (m_model && IsRowSelected())
	{
		MoveRowAt(RowFromItem(m_dvc_ctrl->GetSelection()), -1);
	}
}

void BehaviourScriptEditorCtrl::MoveRowDown()
{
	if (m_model && IsRowSelected())
	{
		MoveRowAt(RowFromItem(m_dvc_ctrl->GetSelection()), 1);
	}
}

bool BehaviourScriptEditorCtrl::IsRowSelected() const
{
	return RowFromItem(m_dvc_ctrl->GetSelection()) >= 0;
}

bool BehaviourScriptEditorCtrl::IsSelTop() const
{
	return RowFromItem(m_dvc_ctrl->GetSelection()) <= 0;
}

bool BehaviourScriptEditorCtrl::IsSelBottom() const
{
	return !m_model || RowFromItem(m_dvc_ctrl->GetSelection()) >= static_cast<int>(m_model->GetRowCount()) - 1;
}

void BehaviourScriptEditorCtrl::UpdateButtonStates()
{
	const bool loaded = m_model != nullptr;
	const bool selected = loaded && IsRowSelected();
	m_append_button->Enable(loaded);
	m_insert_button->Enable(loaded);
	m_delete_button->Enable(selected);
	m_move_up_button->Enable(selected && !IsSelTop());
	m_move_down_button->Enable(selected && !IsSelBottom());
}

void BehaviourScriptEditorCtrl::UpdateStatus()
{
	wxString text;
	if (m_model)
	{
		// What saving (asm or ROM) would refuse - e.g. a goto made dangling by deleting its
		// target, which the row only shows in red.
		const std::string problem = m_model->GetProblem();
		if (!problem.empty())
		{
			text = "Cannot be saved: " + wxString::FromUTF8(problem);
		}
		if (m_model->FallsThrough())
		{
			// Same wording as the YAML export's comment (BehaviourYamlConverter).
			const int next = m_behaviour_script + 1;
			const wxString next_name = (next < Behaviours::MAX_SCRIPTS)
				? wxString(StrWPrintf(L"[%03d] %ls", next, Behaviours::GetDisplayName(next).c_str()))
				: wxString("the bytes after the behaviour table");
			if (!text.empty())
			{
				text += "\n";
			}
			text += (m_model->GetRowCount() == 0)
				? "Empty: the game runs " + next_name + " in its place."
				: "No terminating command: after the last one the game runs on into " + next_name + ".";
		}
	}
	else if (m_gd && m_behaviour_script >= 0)
	{
		// RecreateModel() set the load error.
		text = m_status->GetLabelText();
	}
	if (m_status->GetLabelText() != text || m_status->IsShown() != !text.empty())
	{
		m_status->SetLabelText(text);
		m_status->Show(!text.empty());
		Layout();
	}
}

void BehaviourScriptEditorCtrl::OnSelectionChange(wxDataViewEvent& evt)
{
	UpdateButtonStates();
	evt.Skip();
}

int BehaviourScriptEditorCtrl::RowFromItem(const wxDataViewItem& item) const
{
	if (!m_model || !item.IsOk()) return -1;
	const auto row = m_model->GetRow(item);
	return row < m_model->GetRowCount() ? static_cast<int>(row) : -1;
}

void BehaviourScriptEditorCtrl::SelectRow(int row)
{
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
	UpdateButtonStates();
}

void BehaviourScriptEditorCtrl::OnContextMenu(wxDataViewEvent& evt)
{
	if (!m_model)
	{
		return;
	}
	const int row = RowFromItem(evt.GetItem());
	if (row < 0)
	{
		return;
	}
	m_dvc_ctrl->Select(evt.GetItem());
	UpdateButtonStates();

	// Unlike ScriptEditorCtrl there are no per-type submenus here: with ~105 command types,
	// Add just inserts a default Pause and the command is picked in the row's own editor.
	wxMenu menu;
	menu.Append(ID_CTX_ADD_ABOVE, "Add Above");
	menu.Append(ID_CTX_ADD_BELOW, "Add Below");
	menu.Append(ID_CTX_DELETE, "Delete");
	menu.AppendSeparator();
	menu.Append(ID_CTX_MOVE_UP, "Move Up")->Enable(row > 0);
	menu.Append(ID_CTX_MOVE_DOWN, "Move Down")->Enable(row < static_cast<int>(m_model->GetRowCount()) - 1);
	menu.AppendSeparator();
	menu.Append(ID_CTX_EDIT, "Edit");

	// If this row starts a cutscene, offer to jump to that cutscene's handler.
	const auto* cmd = m_model->GetCommand(static_cast<unsigned int>(row));
	const std::optional<int> cutscene = cmd ? CutsceneIndexOf(*cmd) : std::nullopt;
	const std::optional<int> playback = cmd ? PlaybackIndexOf(*cmd) : std::nullopt;
	const std::optional<int> trigger = cmd ? TriggerIndexOf(*cmd) : std::nullopt;
	if (cutscene)
	{
		menu.AppendSeparator();
		menu.Append(ID_CTX_OPEN_CUTSCENE,
			wxString::Format("Open Cutscene $%03X", static_cast<unsigned>(*cutscene)));
	}
	if (playback)
	{
		menu.AppendSeparator();
		menu.Append(ID_CTX_OPEN_PLAYBACK,
			wxString::Format("Open Playback Script $%03X", static_cast<unsigned>(*playback)));
	}
	if (trigger)
	{
		menu.AppendSeparator();
		menu.Append(ID_CTX_OPEN_TRIGGER,
			wxString::Format("Open Trigger Action $%02X", static_cast<unsigned>(*trigger)));
	}

	const int script = m_behaviour_script;
	const int action = GetPopupMenuSelectionFromUser(menu);
	if (!m_model || script != m_behaviour_script || row >= static_cast<int>(m_model->GetRowCount())) return;
	switch (action)
	{
	case ID_CTX_ADD_ABOVE:
		AddRowAt(row, false);
		break;
	case ID_CTX_ADD_BELOW:
		AddRowAt(row, true);
		break;
	case ID_CTX_DELETE:
		DeleteRowAt(row);
		break;
	case ID_CTX_MOVE_UP:
		MoveRowAt(row, -1);
		break;
	case ID_CTX_MOVE_DOWN:
		MoveRowAt(row, 1);
		break;
	case ID_CTX_EDIT:
		EditRowAt(row);
		break;
	case ID_CTX_OPEN_CUTSCENE:
		if (cutscene)
		{
			CutsceneEditorDialog dlg(this, m_gd, *cutscene);
			dlg.ShowModal();
		}
		break;
	case ID_CTX_OPEN_PLAYBACK:
		if (playback)
		{
			InputScriptDialog dlg(this, m_gd, *playback);
			dlg.ShowModal();
		}
		break;
	case ID_CTX_OPEN_TRIGGER:
		if (trigger)
		{
			TriggerActionEditorDialog dlg(this, m_gd, *trigger);
			dlg.ShowModal();
		}
		break;
	default:
		break;
	}
}

void BehaviourScriptEditorCtrl::AddRowAt(int row, bool below)
{
	const int insert_pos = below ? row + 1 : row;
	if (auto* renderer = EditingRenderer()) renderer->FinishEditing();
	if (m_model && m_model->AddRow(insert_pos)) SelectRow(insert_pos);
}

void BehaviourScriptEditorCtrl::DeleteRowAt(int row)
{
	if (auto* renderer = EditingRenderer()) renderer->FinishEditing();
	if (!m_model || !m_model->DeleteRow(row)) return;
	if (m_model->GetRowCount())
	{
		SelectRow(std::min(row, static_cast<int>(m_model->GetRowCount()) - 1));
	}
	else
	{
		m_dvc_ctrl->UnselectAll();
		UpdateButtonStates();
	}
}

void BehaviourScriptEditorCtrl::MoveRowAt(int row, int direction)
{
	if (auto* renderer = EditingRenderer()) renderer->FinishEditing();
	const int other = row + direction;
	if (m_model && row >= 0 && other >= 0 && m_model->SwapRows(row, other)) SelectRow(other);
}

void BehaviourScriptEditorCtrl::EditRowAt(int row)
{
	if (m_model && m_model->GetCommand(row) && !EditingRenderer())
		m_dvc_ctrl->EditItem(m_model->GetItem(row), m_dvc_ctrl->GetColumn(1));
}
