#include <script/ScriptEditorCtrl.h>
#include <misc/DataViewModelAssociate.h>
#include <wx/wupdlock.h>
#include <wx/wrapsizer.h>
#include <script/ScriptDataViewRenderer.h>
#include <script/ScriptTableTreeEditorDialog.h>
#include <script/CutsceneEditorDialog.h>

#ifdef __WXGTK__
#include <gtk/gtk.h>
#endif

#include <algorithm>
#include <array>

namespace
{
// Mirrors the old inline type-change dropdown's order/labels exactly, so the context menu's
// "Change Type" submenu reads the same way it always has.
struct TypeOption
{
	const char* label;
	Landstalker::ScriptTableEntryType type;
};
const std::array<TypeOption, 12> kTypeOptions = { {
	{ "String", Landstalker::ScriptTableEntryType::STRING },
	{ "Set Item", Landstalker::ScriptTableEntryType::ITEM_LOAD },
	{ "Load Global Char", Landstalker::ScriptTableEntryType::GLOBAL_CHAR_LOAD },
	{ "Set Number", Landstalker::ScriptTableEntryType::NUMBER_LOAD },
	{ "Set Flag", Landstalker::ScriptTableEntryType::SET_FLAG },
	{ "Give Item To Player", Landstalker::ScriptTableEntryType::GIVE_ITEM },
	{ "Give Money To Player", Landstalker::ScriptTableEntryType::GIVE_MONEY },
	{ "Play BGM", Landstalker::ScriptTableEntryType::PLAY_BGM },
	{ "Set Character", Landstalker::ScriptTableEntryType::SET_SPEAKER },
	{ "Set Global Char", Landstalker::ScriptTableEntryType::SET_GLOBAL_SPEAKER },
	{ "Play Cutscene", Landstalker::ScriptTableEntryType::PLAY_CUTSCENE },
	{ "Custom", Landstalker::ScriptTableEntryType::INVALID },
} };

enum
{
	ID_CTX_DELETE = wxID_HIGHEST + 600,
	ID_CTX_MOVE_UP,
	ID_CTX_MOVE_DOWN,
	ID_CTX_EDIT,
	ID_CTX_CHANGE_TYPE_BASE,
	ID_CTX_ADD_ABOVE_BASE = ID_CTX_CHANGE_TYPE_BASE + static_cast<int>(kTypeOptions.size()),
	ID_CTX_ADD_BELOW_BASE = ID_CTX_ADD_ABOVE_BASE + static_cast<int>(kTypeOptions.size())
};
}

wxBEGIN_EVENT_TABLE(ScriptEditorCtrl, wxPanel)
EVT_DATAVIEW_SELECTION_CHANGED(wxID_ANY, ScriptEditorCtrl::OnSelectionChange)
EVT_DATAVIEW_ITEM_CONTEXT_MENU(wxID_ANY, ScriptEditorCtrl::OnContextMenu)
wxEND_EVENT_TABLE()

ScriptEditorCtrl::ScriptEditorCtrl(wxWindow* parent)
  : wxPanel(parent),
	m_model(nullptr)
{
	wxBoxSizer* vsizer = new wxBoxSizer(wxVERTICAL);
	this->SetSizer(vsizer);

	wxBoxSizer* button_sizer = new wxWrapSizer(wxHORIZONTAL, wxREMOVE_LEADING_SPACES);
	auto add_button = [this, button_sizer](const wxString& label, auto action)
	{
		auto* button = new wxButton(this, wxID_ANY, label);
		button->Bind(wxEVT_BUTTON, [action](wxCommandEvent&) { action(); });
		button_sizer->Add(button, 0, wxRIGHT, 4);
		return button;
	};
	m_append_button = add_button("Append", [this] { AppendRow(); });
	m_insert_above_button = add_button("Insert Above", [this] { ShowTypeMenu(m_insert_above_button, ID_CTX_ADD_ABOVE_BASE); });
	m_insert_below_button = add_button("Insert Below", [this] { ShowTypeMenu(m_insert_below_button, ID_CTX_ADD_BELOW_BASE); });
	m_edit_button = add_button("Edit", [this] { EditRowAt(RowFromItem(m_dvc_ctrl->GetSelection())); });
	m_change_type_button = add_button("Change Type", [this] { ShowTypeMenu(m_change_type_button, ID_CTX_CHANGE_TYPE_BASE); });
	m_delete_button = add_button("Delete", [this] { DeleteRow(); });
	m_move_up_button = add_button("Move Up", [this] { MoveRowUp(); });
	m_move_down_button = add_button("Move Down", [this] { MoveRowDown(); });
	vsizer->Add(button_sizer, 0, wxALL | wxEXPAND, 4);

	m_dvc_ctrl = new wxDataViewCtrl(this, wxID_ANY);
	vsizer->Add(m_dvc_ctrl, 1, wxALL | wxEXPAND, 5);

	// Hyperlinked cutscene/character names: hover shows a hand cursor, single click opens that
	// entry's script tree popup.
#ifdef __WXGTK__
	// wx-level mouse events are unusable here on GTK: the native GtkTreeView consumes left
	// button presses (selection handling) before wx ever raises wxEVT_LEFT_DOWN, and motion
	// positions arrive in bin-window coordinates while GetItemRect() reports widget coordinates
	// (offset by the header height - the "link hot zone one row too low" bug). Hooking the
	// treeview's own signals gets bin-window coordinates that gtk_tree_view_get_path_at_pos()
	// resolves natively, plus (for clicks) the ability to return TRUE and genuinely consume the
	// press so a link click doesn't also select the row or start a cell edit.
	GtkWidget* treeview = m_dvc_ctrl->GtkGetTreeView();
	g_signal_connect(treeview, "button_press_event",
		G_CALLBACK(+[](GtkWidget* widget, GdkEventButton* event, gpointer data) -> gboolean
		{
			if (event->button != 1 || event->type != GDK_BUTTON_PRESS
				|| event->window != gtk_tree_view_get_bin_window(GTK_TREE_VIEW(widget)))
			{
				return FALSE;
			}
			auto* ctrl = static_cast<ScriptEditorCtrl*>(data);
			return ctrl->OnTreeViewLeftDown(static_cast<int>(event->x), static_cast<int>(event->y)) ? TRUE : FALSE;
		}), this);
	g_signal_connect(treeview, "motion_notify_event",
		G_CALLBACK(+[](GtkWidget* widget, GdkEventMotion* event, gpointer data) -> gboolean
		{
			int x = static_cast<int>(event->x);
			int y = static_cast<int>(event->y);
			if (event->is_hint)
			{
				gdk_window_get_device_position(event->window, event->device, &x, &y, nullptr);
			}
			if (event->window == gtk_tree_view_get_bin_window(GTK_TREE_VIEW(widget)))
			{
				static_cast<ScriptEditorCtrl*>(data)->OnTreeViewMotion(x, y);
			}
			return FALSE;
		}), this);
#else
	// Bound on the main window (the row area) - same pattern PaletteListFrame uses for its
	// in-row hover behaviour.
	m_dvc_ctrl->GetMainWindow()->Bind(wxEVT_MOTION, &ScriptEditorCtrl::OnMouseMove, this);
	m_dvc_ctrl->GetMainWindow()->Bind(wxEVT_LEFT_DOWN, &ScriptEditorCtrl::OnLeftDown, this);
#endif

	m_dvc_ctrl->GetMainWindow()->Bind(wxEVT_LEAVE_WINDOW, [this](wxMouseEvent& event) {
		SetHandCursor(false);
		event.Skip();
	});
	m_dvc_ctrl->Bind(wxEVT_DATAVIEW_ITEM_VALUE_CHANGED, [this](wxDataViewEvent& event) {
		UpdateButtonStates();
		event.Skip();
	});
	// Keep row shortcuts out of text controls and searchable dropdowns.
	m_dvc_ctrl->Bind(wxEVT_CHAR_HOOK, [this](wxKeyEvent& event) {
		if (m_model && !EditingRenderer())
		{
			const auto key = event.GetKeyCode();
			if (event.GetModifiers() == wxMOD_NONE && key == WXK_INSERT) return InsertRow();
			if (event.GetModifiers() == wxMOD_NONE && key == WXK_DELETE) return DeleteRow();
			if (event.GetModifiers() == wxMOD_CONTROL && key == WXK_UP) return MoveRowUp();
			if (event.GetModifiers() == wxMOD_CONTROL && key == WXK_DOWN) return MoveRowDown();
		}
		event.Skip();
	});
	UpdateButtonStates();
}

ScriptEditorCtrl::~ScriptEditorCtrl()
{
#ifdef __WXGTK__
	g_signal_handlers_disconnect_by_data(m_dvc_ctrl->GtkGetTreeView(), this);
#endif
	if (auto* renderer = EditingRenderer()) renderer->CancelEditing();
}

wxDataViewRenderer* ScriptEditorCtrl::EditingRenderer() const
{
	if (m_dvc_ctrl->GetColumnCount() < 2) return nullptr;
	auto* renderer = m_dvc_ctrl->GetColumn(1)->GetRenderer();
	return renderer->GetEditorCtrl() ? renderer : nullptr;
}

void ScriptEditorCtrl::CommitPendingEdits()
{
	if (auto* renderer = EditingRenderer()) renderer->FinishEditing();
}

void ScriptEditorCtrl::SetGameData(std::shared_ptr<Landstalker::GameData> gd, int start, int count)
{
	// Lock the native view too, as GTK can lay out its columns independently.
	wxWindowUpdateLocker panel_lock(this);
	wxWindowUpdateLocker view_lock(m_dvc_ctrl);
	ClearGameData();
	if (!gd || !gd->GetStringData() || !gd->GetScriptData() || !gd->GetScriptData()->GetScript()) return;
	m_gd = gd;
	m_model = (start >= 0 && count >= 0)
		? new ScriptDataViewModel(gd, static_cast<unsigned int>(start), static_cast<unsigned int>(count))
		: new ScriptDataViewModel(gd);

	AssociateDataViewModel(m_dvc_ctrl, m_model);
	m_model->DecRef();
	m_model->InitControl(m_dvc_ctrl);
	UpdateUI();
}

void ScriptEditorCtrl::ClearGameData()
{
	if (auto* renderer = EditingRenderer()) renderer->CancelEditing();
	SetHandCursor(false);
	m_model = nullptr;
	m_gd.reset();
	m_dvc_ctrl->ClearColumns();
	if (m_dvc_ctrl->GetModel()) AssociateDataViewModel(m_dvc_ctrl, nullptr);
	UpdateButtonStates();
}

void ScriptEditorCtrl::SelectRow(int row)
{
	const auto item = ItemFromRow(row);
	if (!item.IsOk()) return;
#ifdef __WXGTK__
	// Avoid GTK's deferred EnsureVisible scroll after a reset or project close.
	auto* path = gtk_tree_path_new_from_indices(row, -1);
	gtk_tree_view_set_cursor(GTK_TREE_VIEW(m_dvc_ctrl->GtkGetTreeView()), path, nullptr, FALSE);
	gtk_tree_path_free(path);
#else
	m_dvc_ctrl->SetCurrentItem(item);
	m_dvc_ctrl->Select(item);
	m_dvc_ctrl->EnsureVisible(item);
#endif
}

void ScriptEditorCtrl::Open(int row)
{
	if (!m_model) return;
	if (m_model->GetCount() != m_model->GetRowCount()) RefreshData();
	SelectRow(row);
	UpdateUI();
}

void ScriptEditorCtrl::RefreshData()
{
	if (!m_model) return;
	if (auto* renderer = EditingRenderer()) renderer->CancelEditing();
	if (m_model->GetCount() != m_model->GetRowCount())
		m_model->Reset(m_model->GetRowCount());
	else
		m_dvc_ctrl->Refresh(false);
	UpdateUI();
}

void ScriptEditorCtrl::AppendRow()
{
	if (!m_model) return;
	CommitPendingEdits();
	AddRowAt(m_model->AppendPosition(), false, Landstalker::ScriptTableEntryType::STRING);
}

void ScriptEditorCtrl::InsertRow()
{
	const int row = RowFromItem(m_dvc_ctrl->GetSelection());
	AddRowAt(std::max(0, row), false, Landstalker::ScriptTableEntryType::STRING);
}

void ScriptEditorCtrl::DeleteRow()
{
	if (IsRowSelected())
	{
		DeleteRowAt(RowFromItem(m_dvc_ctrl->GetSelection()));
	}
}

void ScriptEditorCtrl::MoveRowUp()
{
	if (IsRowSelected())
	{
		MoveRowAt(RowFromItem(m_dvc_ctrl->GetSelection()), -1);
	}
}

void ScriptEditorCtrl::MoveRowDown()
{
	if (IsRowSelected())
	{
		MoveRowAt(RowFromItem(m_dvc_ctrl->GetSelection()), 1);
	}
}

bool ScriptEditorCtrl::IsRowSelected() const
{
	return RowFromItem(m_dvc_ctrl->GetSelection()) >= 0;
}

void ScriptEditorCtrl::UpdateUI()
{
	UpdateButtonStates();
	if (m_gd && m_model && m_model->IsSegment())
	{
		if (auto* dialog = dynamic_cast<wxDialog*>(GetParent()))
		{
			const auto count = m_model->GetRowCount();
			const wxString title = count ? wxString::Format("Script %04X - %04X",
				m_model->ToScriptLine(0), m_model->ToScriptLine(count - 1)) : wxString("Script");
			if (dialog->GetTitle() != title)
			{
				dialog->SetTitle(title);
			}
		}
	}
}

void ScriptEditorCtrl::UpdateButtonStates()
{
	const bool loaded = m_model && m_gd;
	const bool selected = loaded && IsRowSelected();
	const int row = selected ? RowFromItem(m_dvc_ctrl->GetSelection()) : -1;
	const auto type = Landstalker::ScriptTableEntryType::STRING;
	m_append_button->Enable(loaded && m_model->CanAddRow(m_model->AppendPosition(), type));
	m_insert_above_button->Enable(selected && m_model->CanAddRow(row, type));
	m_insert_below_button->Enable(selected && m_model->CanAddRow(row + 1, type));
	m_edit_button->Enable(selected);
	m_change_type_button->Enable(selected);
	m_delete_button->Enable(selected && m_model->CanDeleteRow(row));
	m_move_up_button->Enable(row > 0 && m_model->CanSwapRows(row, row - 1));
	m_move_down_button->Enable(selected && m_model->CanSwapRows(row, row + 1));
}

void ScriptEditorCtrl::OnSelectionChange(wxDataViewEvent& evt)
{
	UpdateButtonStates();
	evt.Skip();
}

int ScriptEditorCtrl::RowFromItem(const wxDataViewItem& item) const
{
	if (!m_model || !item.IsOk()) return -1;
	const auto row = m_model->GetRow(item);
	return row < m_model->GetRowCount() ? static_cast<int>(row) : -1;
}

wxDataViewItem ScriptEditorCtrl::ItemFromRow(int row) const
{
	if (!m_model || row < 0 || static_cast<unsigned>(row) >= m_model->GetCount()) return {};
	return m_model->GetItem(row);
}

void ScriptEditorCtrl::OnContextMenu(wxDataViewEvent& evt)
{
	if (!m_gd)
	{
		return;
	}
	const int row = RowFromItem(evt.GetItem());
	if (row < 0)
	{
		return;
	}
	CommitPendingEdits();
	m_dvc_ctrl->Select(evt.GetItem());
	UpdateUI();

	wxMenu menu;
	auto add_types = [&](const wxString& label, int base)
	{
		auto* types = new wxMenu();
		PopulateTypeMenu(*types, row, base);
		menu.AppendSubMenu(types, label);
	};
	add_types("Insert Above", ID_CTX_ADD_ABOVE_BASE);
	add_types("Insert Below", ID_CTX_ADD_BELOW_BASE);
	menu.Append(ID_CTX_DELETE, "Delete")->Enable(m_model->CanDeleteRow(row));
	menu.AppendSeparator();
	menu.Append(ID_CTX_MOVE_UP, "Move Up")->Enable(row > 0 && m_model->CanSwapRows(row, row - 1));
	menu.Append(ID_CTX_MOVE_DOWN, "Move Down")->Enable(m_model->CanSwapRows(row, row + 1));
	menu.AppendSeparator();
	menu.Append(ID_CTX_EDIT, "Edit");
	add_types("Change Type", ID_CTX_CHANGE_TYPE_BASE);

	RunRowAction(row, GetPopupMenuSelectionFromUser(menu));
}

void ScriptEditorCtrl::PopulateTypeMenu(wxMenu& menu, int row, int base) const
{
	for (const auto& option : kTypeOptions)
	{
		const bool allowed = base == ID_CTX_CHANGE_TYPE_BASE
			? m_model->CanChangeRowType(row, option.type)
			: m_model->CanAddRow(row + (base == ID_CTX_ADD_BELOW_BASE ? 1 : 0), option.type);
		menu.Append(base + static_cast<int>(menu.GetMenuItemCount()), option.label)->Enable(allowed);
	}
}

void ScriptEditorCtrl::ShowTypeMenu(wxButton* button, int base)
{
	CommitPendingEdits();
	if (!IsRowSelected()) return;
	const int row = RowFromItem(m_dvc_ctrl->GetSelection());
	wxMenu menu;
	PopulateTypeMenu(menu, row, base);
	RunRowAction(row, button->GetPopupMenuSelectionFromUser(menu, 0, button->GetSize().y));
}

void ScriptEditorCtrl::RunRowAction(int row, int selection)
{
	if (!m_model || selection < ID_CTX_DELETE)
	{
		return;
	}

	// Checked highest-base-first since the ID ranges are laid out back-to-back in ascending order
	// (CHANGE_TYPE_BASE < ADD_ABOVE_BASE < ADD_BELOW_BASE) - the first (lowest) range's own bound
	// check would otherwise also swallow selections that actually belong to a later range.
	if (selection >= ID_CTX_ADD_BELOW_BASE)
	{
		const std::size_t idx = static_cast<std::size_t>(selection - ID_CTX_ADD_BELOW_BASE);
		if (idx < kTypeOptions.size())
		{
			AddRowAt(row, true, kTypeOptions[idx].type);
		}
		return;
	}

	if (selection >= ID_CTX_ADD_ABOVE_BASE)
	{
		const std::size_t idx = static_cast<std::size_t>(selection - ID_CTX_ADD_ABOVE_BASE);
		if (idx < kTypeOptions.size())
		{
			AddRowAt(row, false, kTypeOptions[idx].type);
		}
		return;
	}

	if (selection >= ID_CTX_CHANGE_TYPE_BASE)
	{
		const std::size_t idx = static_cast<std::size_t>(selection - ID_CTX_CHANGE_TYPE_BASE);
		if (idx < kTypeOptions.size())
		{
			ChangeRowTypeAt(row, kTypeOptions[idx].type);
		}
		return;
	}

	switch (selection)
	{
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
	default:
		break;
	}
}

void ScriptEditorCtrl::AddRowAt(int row, bool below, Landstalker::ScriptTableEntryType type)
{
	if (!m_model || row < 0) return;
	CommitPendingEdits();
	const int insert_pos = below ? row + 1 : row;
	if (!m_model->AddRow(insert_pos, type))
	{
		return;
	}
	SelectRow(insert_pos);
	UpdateUI();
}

void ScriptEditorCtrl::DeleteRowAt(int row)
{
	if (!m_model || row < 0) return;
	CommitPendingEdits();
	if (!m_model->DeleteRow(row))
	{
		return;
	}
	if (m_model->GetRowCount() > 0)
	{
		const int new_sel = std::min(row, static_cast<int>(m_model->GetRowCount()) - 1);
		SelectRow(new_sel);
	}
	UpdateUI();
}

void ScriptEditorCtrl::MoveRowAt(int row, int direction)
{
	if (!m_model || row < 0) return;
	CommitPendingEdits();
	const int other = row + direction;
	if (other < 0 || other >= static_cast<int>(m_model->GetRowCount()))
	{
		return;
	}
	if (!m_model->SwapRows(std::min(row, other), std::max(row, other)))
	{
		return;
	}
	SelectRow(other);
	UpdateUI();
}

void ScriptEditorCtrl::EditRowAt(int row)
{
	if (!m_model || row < 0) return;
	CommitPendingEdits();
	if (ItemFromRow(row).IsOk()) m_dvc_ctrl->EditItem(ItemFromRow(row), m_dvc_ctrl->GetColumn(1));
}

void ScriptEditorCtrl::ChangeRowTypeAt(int row, Landstalker::ScriptTableEntryType type)
{
	if (!m_model || row < 0) return;
	CommitPendingEdits();
	m_model->ChangeRowType(row, type);
	UpdateUI();
}

std::optional<ScriptEntryLink::Target> ScriptEditorCtrl::ResolveLinkForCell(int row, const wxPoint& cell_pos) const
{
	if (!m_gd || !m_model || row < 0 || static_cast<unsigned>(row) >= m_model->GetRowCount() || m_dvc_ctrl->GetColumnCount() < 2)
	{
		return std::nullopt;
	}
	const long line = m_model->ToScriptLine(row);
	auto* renderer = dynamic_cast<ScriptDataViewRenderer*>(m_dvc_ctrl->GetColumn(1)->GetRenderer());
	if (!renderer) return std::nullopt;
	const auto link_rect = renderer->GetLinkHitRect(line);
	if (!link_rect || !link_rect->Contains(cell_pos))
	{
		return std::nullopt;
	}
	// Re-resolve from the live entry rather than trusting the render-time capture alone - rows
	// can change under a stale hit rect between repaints.
	const auto script = m_gd->GetScriptData()->GetScript();
	if (!script || line >= static_cast<long>(script->GetScriptLineCount()))
	{
		return std::nullopt;
	}
	return ScriptEntryLink::Resolve(m_gd, script->GetScriptLine(line));
}

void ScriptEditorCtrl::SetHandCursor(bool over_link)
{
	if (over_link != m_hand_cursor_active)
	{
		m_hand_cursor_active = over_link;
		m_dvc_ctrl->GetMainWindow()->SetCursor(over_link ? wxCursor(wxCURSOR_HAND) : wxCursor(wxCURSOR_DEFAULT));
	}
}

void ScriptEditorCtrl::OpenLinkPopup(const ScriptEntryLink::Target& link)
{
	// Deferred via CallAfter so the click's own event processing fully unwinds before a modal
	// event loop starts - opening the dialog mid-click leaves the dataview's mouse state stale.
	CallAfter([this, link, project = m_gd]()
	{
		if (!m_model || !project || project != m_gd || IsBeingDeleted()) return;
		CommitPendingEdits();
		// Snapshot the viewport before the refresh - the model Reset() inside RefreshData()
		// scrolls the view back to the top otherwise. Captured as row indices, not items: rows
		// can be deleted by editors nested inside the popup, so both are re-clamped afterwards.
		const int top_row = RowFromItem(m_dvc_ctrl->GetTopItem());
		const int sel_row = RowFromItem(m_dvc_ctrl->GetSelection());

		// A cutscene index resolves to its dialogueactions handler (the real target of the index),
		// not the script-VM cutscene table; a character reference stays on the character tree.
		if (link.is_cutscene)
		{
			CutsceneEditorDialog dlg(this, m_gd, link.entry);
			dlg.ShowModal();
		}
		else
		{
			ScriptTableTreeEditorDialog dlg(this, m_gd, ScriptTableTreeCategory::CHARACTER, link.entry);
			dlg.ShowModal();
		}
		if (!m_model || project != m_gd || IsBeingDeleted()) return;
		const bool resized = m_model->GetCount() != m_model->GetRowCount();
		wxWindowUpdateLocker lock(m_dvc_ctrl);
		RefreshData();
		if (!resized) return;
		const int count = static_cast<int>(m_model->GetRowCount());
		if (sel_row >= 0) SelectRow(std::min(sel_row, count - 1));
		if (top_row >= 0 && count > 0)
		{
#ifdef __WXGTK__
			auto* path = gtk_tree_path_new_from_indices(std::min(top_row, count - 1), -1);
			gtk_tree_view_scroll_to_cell(GTK_TREE_VIEW(m_dvc_ctrl->GtkGetTreeView()), path, nullptr, TRUE, 0, 0);
			gtk_tree_path_free(path);
#else
			m_dvc_ctrl->EnsureVisible(ItemFromRow(count - 1));
			m_dvc_ctrl->EnsureVisible(ItemFromRow(std::min(top_row, count - 1)));
#endif
		}
	});
}

#ifdef __WXGTK__

std::optional<ScriptEntryLink::Target> ScriptEditorCtrl::ResolveLinkAtBinPos(int x, int y) const
{
	if (!m_gd || !m_model || m_dvc_ctrl->GetColumnCount() < 2)
	{
		return std::nullopt;
	}
	GtkTreeView* treeview = GTK_TREE_VIEW(m_dvc_ctrl->GtkGetTreeView());
	GtkTreePath* path = nullptr;
	GtkTreeViewColumn* column = nullptr;
	gint cell_x = 0;
	gint cell_y = 0;
	if (!gtk_tree_view_get_path_at_pos(treeview, x, y, &path, &column, &cell_x, &cell_y) || !path)
	{
		return std::nullopt;
	}
	std::optional<ScriptEntryLink::Target> target;
	// The Value column's GTK handle - wx stores the GtkTreeViewColumn pointer as its "handle".
	if (gtk_tree_path_get_depth(path) == 1
		&& reinterpret_cast<GtkWidget*>(column) == m_dvc_ctrl->GetColumn(1)->GetGtkHandle())
	{
		const int row = gtk_tree_path_get_indices(path)[0];
		// cell_x/cell_y from gtk_tree_view_get_path_at_pos() are already cell-relative - the
		// exact space the renderer's hit rects are stored in.
		target = ResolveLinkForCell(row, wxPoint(cell_x, cell_y));
	}
	gtk_tree_path_free(path);
	return target;
}

bool ScriptEditorCtrl::OnTreeViewLeftDown(int x, int y)
{
	const auto target = ResolveLinkAtBinPos(x, y);
	if (!target)
	{
		return false;
	}
	// Returning true consumes the press at the GTK level: a link click must not additionally
	// select the row or (on an already-selected row) start the cell editor beneath the popup.
	OpenLinkPopup(*target);
	return true;
}

void ScriptEditorCtrl::OnTreeViewMotion(int x, int y)
{
	SetHandCursor(ResolveLinkAtBinPos(x, y).has_value());
}

#else

std::optional<ScriptEntryLink::Target> ScriptEditorCtrl::ResolveLinkAt(const wxPoint& pos) const
{
	// The event arrives in the main window's space; HitTest()/GetItemRect() work in the
	// control's own client space.
	const wxPoint ctrl_pos = m_dvc_ctrl->ScreenToClient(m_dvc_ctrl->GetMainWindow()->ClientToScreen(pos));
	wxDataViewItem item;
	wxDataViewColumn* col = nullptr;
	m_dvc_ctrl->HitTest(ctrl_pos, item, col);
	if (!item.IsOk() || m_dvc_ctrl->GetColumnCount() < 2 || col != m_dvc_ctrl->GetColumn(1))
	{
		return std::nullopt;
	}
	const wxRect cell_rect = m_dvc_ctrl->GetItemRect(item, col);
	return ResolveLinkForCell(RowFromItem(item), ctrl_pos - cell_rect.GetTopLeft());
}

void ScriptEditorCtrl::OnMouseMove(wxMouseEvent& evt)
{
	SetHandCursor(ResolveLinkAt(evt.GetPosition()).has_value());
	evt.Skip();
}

void ScriptEditorCtrl::OnLeftDown(wxMouseEvent& evt)
{
	const auto target = ResolveLinkAt(evt.GetPosition());
	if (!target)
	{
		evt.Skip();
		return;
	}
	// Deliberately not skipping: the click is consumed by the link, so it must not additionally
	// select the row or (on an already-selected row) start the cell editor beneath the popup.
	OpenLinkPopup(*target);
}

#endif
