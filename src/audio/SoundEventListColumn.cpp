#include <audio/SoundEventListColumn.h>

#include <algorithm>

#include <wx/artprov.h>
#include <wx/bmpbuttn.h>
#include <wx/button.h>
#include <wx/listctrl.h>
#include <wx/menu.h>
#include <wx/msgdlg.h>
#include <wx/panel.h>
#include <wx/sizer.h>
#include <wx/statbox.h>

#include <audio/SoundEventEditDialog.h>

namespace
{
	constexpr int TOOLBAR_BUTTON_SIZE = 24;

	wxButton* MakeToolButton(wxWindow* parent, const wxArtID& art, const wxString& tooltip)
	{
		auto* btn = new wxBitmapButton(parent, wxID_ANY,
			wxArtProvider::GetBitmap(art, wxART_BUTTON, parent->FromDIP(wxSize(16, 16))),
			wxDefaultPosition, parent->FromDIP(wxSize(TOOLBAR_BUTTON_SIZE, TOOLBAR_BUTTON_SIZE)));
		btn->SetToolTip(tooltip);
		return btn;
	}
}

// Keep a snapshot for paint callbacks so scrolling never copies the channel
// or reads a different track while the editor is switching selections.
class SoundEventListColumn::EventList : public wxListView
{
public:
	explicit EventList(wxWindow* parent)
		: wxListView(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize,
			wxLC_REPORT | wxLC_SINGLE_SEL | wxLC_VIRTUAL)
	{
	}

	void SetEvents(SoundEventChannelKind kind, EventStream events)
	{
		const auto selected = GetFirstSelected();
		if (selected >= 0) Select(selected, false);
		if (kind == m_kind && events == m_events) return;
		m_kind = kind;
		m_events = std::move(events);
		if (GetItemCount() != static_cast<long>(m_events.size()))
			SetItemCount(static_cast<long>(m_events.size()));
		Refresh(false);
	}

	const EventStream& Events() const { return m_events; }

	void ApplyEdit(EventStream events, long first, long last)
	{
		const auto count = static_cast<long>(events.size());
		m_events = std::move(events);
		if (count != GetItemCount()) SetItemCount(count);
		if (first < count) RefreshItems(first, std::min(last, count - 1));
	}

	void Highlight(long row)
	{
		if (row < 0 || row >= GetItemCount()) row = -1;
		if (row == m_current) return;
		const long previous = m_current;
		m_current = row;
		if (!IsShownOnScreen()) return;
		if (previous >= 0 && previous < GetItemCount()) RefreshItem(previous);
		if (row >= 0)
		{
			// Reveal the appropriate edge of the centred page without changing selection.
			const long page = std::max(1, GetCountPerPage());
			const long top = GetTopItem();
			const long target = std::clamp(row - page / 2, 0L, std::max(0L, GetItemCount() - page));
			if (target < top) EnsureVisible(target);
			else if (target > top) EnsureVisible(target + page - 1);
			RefreshItem(row);
		}
	}

private:
	wxItemAttr* OnGetItemAttr(long item) const override
	{
		return item == m_current ? &m_highlight : nullptr;
	}

	long m_current = -1;
	mutable wxItemAttr m_highlight{wxColour(32, 32, 32), wxColour(255, 215, 92), wxNullFont};

	wxString OnGetItemText(long item, long column) const override
	{
		if (item < 0 || static_cast<std::size_t>(item) >= m_events.size()) return {};
		return column == 0 ? wxString::Format("%ld", item) : DescribeSoundEvent(m_kind, m_events[item]);
	}

	SoundEventChannelKind m_kind{};
	EventStream m_events;
};

SoundEventListColumn::SoundEventListColumn(wxWindow* parent, const wxString& label, SoundEventChannelKind kind,
	GetEventsFn get_events, SetEventsFn set_events)
	: m_kind(kind)
	, m_get(std::move(get_events))
	, m_set(std::move(set_events))
{
	m_box = new wxStaticBoxSizer(wxVERTICAL, parent, label);
	wxWindow* box = m_box->GetStaticBox();

	auto* toolbar = new wxBoxSizer(wxHORIZONTAL);
	m_add_btn = MakeToolButton(box, wxART_PLUS, "Add event...");
	m_add_btn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { ShowInsertMenu(); });
	toolbar->Add(m_add_btn, 0, wxRIGHT, 2);
	m_del_btn = MakeToolButton(box, wxART_MINUS, "Delete selected event");
	m_del_btn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { DeleteSelected(); });
	toolbar->Add(m_del_btn, 0, wxRIGHT, 2);
	m_up_btn = MakeToolButton(box, wxART_GO_UP, "Move selected event up");
	m_up_btn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { MoveSelected(-1); });
	toolbar->Add(m_up_btn, 0, wxRIGHT, 2);
	m_down_btn = MakeToolButton(box, wxART_GO_DOWN, "Move selected event down");
	m_down_btn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { MoveSelected(1); });
	toolbar->Add(m_down_btn, 0);
	m_box->Add(toolbar, 0, wxALL, 3);

	// wxListCtrl parented directly under a wxStaticBoxSizer's box computes a wildly inflated
	// CalcMin() on this wx/GTK combination (measured ~395px wide for a list whose own
	// GetMinSize()/GetBestSize() both correctly report ~169px) - the static box sizer's min-size
	// pass appears to special-case a scrolling child rather than trusting its reported size.
	// Wrapping the list in a plain wxPanel with its own sizer sidesteps that: the panel's CalcMin()
	// (computed the normal way, from its child's real min size) is what the static box sizer sees.
	auto* list_wrap = new wxPanel(box);
	auto* list_wrap_sizer = new wxBoxSizer(wxVERTICAL);
	m_list = new EventList(list_wrap);
	m_list->AppendColumn("#", wxLIST_FORMAT_RIGHT, m_list->FromDIP(45));
	m_list->AppendColumn("Event", wxLIST_FORMAT_LEFT, m_list->FromDIP(100));
	m_list->SetMinSize(m_list->FromDIP(wxSize(45 + 100 + 24, 160)));
	const auto on_selection = [this](wxListEvent& evt) { UpdateButtons(); evt.Skip(); };
	m_list->Bind(wxEVT_LIST_ITEM_SELECTED, on_selection);
	m_list->Bind(wxEVT_LIST_ITEM_DESELECTED, on_selection);
	m_list->Bind(wxEVT_LIST_ITEM_ACTIVATED, &SoundEventListColumn::OnItemActivated, this);
	m_list->Bind(wxEVT_CONTEXT_MENU, &SoundEventListColumn::OnContextMenu, this);
	list_wrap_sizer->Add(m_list, 1, wxEXPAND);
	list_wrap->SetSizer(list_wrap_sizer);
	m_box->Add(list_wrap, 1, wxEXPAND | wxALL, 3);
}

wxSizer* SoundEventListColumn::GetSizer() const
{
	return m_box;
}

wxWindow* SoundEventListColumn::GetBoxWindow() const
{
	return m_box->GetStaticBox();
}

void SoundEventListColumn::SetLabel(const wxString& label)
{
	m_box->GetStaticBox()->SetLabel(label);
}

void SoundEventListColumn::SetChannelKind(SoundEventChannelKind kind)
{
	m_kind = kind;
}

void SoundEventListColumn::Refresh()
{
	++m_revision;
	m_list->SetEvents(m_kind, m_get());
	UpdateButtons();
}

void SoundEventListColumn::SetPlayback(bool active, long row)
{
	if (active != m_playing)
	{
		m_playing = active;
		UpdateButtons();
	}
	m_list->Highlight(active ? row : -1);
}

bool SoundEventListColumn::HasListFocus() const
{
	return m_list->HasFocus();
}

void SoundEventListColumn::SetFocus()
{
	m_list->SetFocus();
	if (m_list->GetItemCount() > 0 && m_list->GetFirstSelected() < 0)
	{
		SelectRow(0);
	}
}

bool SoundEventListColumn::CanMove(long row, int direction) const
{
	if (direction != -1 && direction != 1) return false;
	const auto& events = m_list->Events();
	const long count = static_cast<long>(events.size());
	if (row < 0 || row >= count || row + direction < 0 || row + direction >= count) return false;
	// Moving a command past an FF terminator makes it unreachable.
	const auto& later = events[std::max(row, row + direction)];
	return !later.is_command || later.value != 0xFF;
}

void SoundEventListColumn::UpdateButtons()
{
	const long row = m_list->GetFirstSelected();
	m_add_btn->Enable(!m_playing);
	m_del_btn->Enable(!m_playing && row >= 0 && row < m_list->GetItemCount());
	m_up_btn->Enable(!m_playing && CanMove(row, -1));
	m_down_btn->Enable(!m_playing && CanMove(row, 1));
}

void SoundEventListColumn::SelectRow(long row)
{
	if (row < 0 || row >= m_list->GetItemCount())
	{
		return;
	}
	m_list->SetItemState(row, wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED, wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED);
	m_list->EnsureVisible(row);
}

void SoundEventListColumn::ApplyEdit(EventStream events, long first, long last, long selection)
{
	// Refuse to overwrite a stream changed outside this view.
	if (m_playing || m_get() != m_list->Events()) return;
	if (!m_set(events)) return;
	++m_revision;
	m_list->ApplyEdit(std::move(events), first, last);
	SelectRow(selection);
	UpdateButtons();
}

void SoundEventListColumn::InsertDefault(SoundEventInsertKind kind)
{
	if (m_playing) return;
	auto events = m_list->Events();
	const long sel = m_list->GetFirstSelected();
	const long count = static_cast<long>(events.size());
	if (sel >= count) return;
	long pos = sel >= 0 ? sel + 1 : count;
	auto event = MakeDefaultSoundEvent(kind);
	// FF ends decoding. New channels contain just an End, so appending after
	// it would leave every new event unreachable and lost on the next load.
	const bool terminated = !events.empty() && events.back().is_command && events.back().value == 0xFF;
	if (event.is_command && event.value == 0xFF)
	{
		if (terminated)
		{
			if (events.back() == event) { SelectRow(count - 1); return; }
			if (ClassifySoundEvent(events.back()) != SoundEventInsertKind::End)
			{
				const auto revision = m_revision;
				if (wxMessageBox("Replace the existing chain or jump at the end of this channel?",
					"Replace Channel Ending", wxYES_NO | wxNO_DEFAULT | wxICON_WARNING, m_list) != wxYES ||
					revision != m_revision) return;
			}
			events.back() = event;
			ApplyEdit(std::move(events), count - 1, count - 1, count - 1);
			return;
		}
		pos = count;
	}
	else if (terminated && pos == count) --pos;
	events.insert(events.begin() + pos, event);
	ApplyEdit(std::move(events), pos, count, pos);
}

void SoundEventListColumn::DeleteSelected()
{
	if (m_playing) return;
	const long sel = m_list->GetFirstSelected();
	const long count = m_list->GetItemCount();
	if (sel < 0 || sel >= count) return;
	auto events = m_list->Events();
	events.erase(events.begin() + sel);
	ApplyEdit(std::move(events), sel, count - 2, std::min(sel, count - 2));
}

void SoundEventListColumn::MoveSelected(int direction)
{
	const long sel = m_list->GetFirstSelected();
	if (m_playing || !CanMove(sel, direction)) return;
	const long target = sel + direction;
	auto events = m_list->Events();
	std::swap(events[sel], events[target]);
	ApplyEdit(std::move(events), std::min(sel, target), std::max(sel, target), target);
}

void SoundEventListColumn::EditSelected()
{
	if (m_playing) return;
	const long sel = m_list->GetFirstSelected();
	if (sel < 0 || sel >= m_list->GetItemCount()) return;
	auto events = m_list->Events();
	const auto revision = m_revision;
	SoundEventEditDialog dlg(m_list, m_kind, events[sel]);
	if (dlg.ShowModal() == wxID_OK && revision == m_revision && dlg.GetResult() != events[sel])
	{
		events[sel] = dlg.GetResult();
		ApplyEdit(std::move(events), sel, sel, sel);
	}
}

void SoundEventListColumn::BuildInsertMenu(wxMenu& menu, std::vector<SoundEventInsertKind>& kinds_out) const
{
	auto add_item = [&](wxMenu& target, SoundEventInsertKind kind)
	{
		const int id = wxID_HIGHEST + 1 + static_cast<int>(kinds_out.size());
		kinds_out.push_back(kind);
		target.Append(id, SoundEventInsertKindLabel(kind));
	};
	for (auto kind : TopLevelInsertKinds())
	{
		add_item(menu, kind);
	}
	auto* loop_menu = new wxMenu();
	for (auto kind : LoopInsertKinds())
	{
		add_item(*loop_menu, kind);
	}
	menu.AppendSubMenu(loop_menu, "Loop");
	auto* end_menu = new wxMenu();
	for (auto kind : EndInsertKinds())
	{
		add_item(*end_menu, kind);
	}
	menu.AppendSubMenu(end_menu, "End / Jump");
}

void SoundEventListColumn::ShowInsertMenu()
{
	if (m_playing) return;
	wxMenu menu;
	std::vector<SoundEventInsertKind> kinds;
	BuildInsertMenu(menu, kinds);
	const auto revision = m_revision;
	const int id = m_add_btn->GetPopupMenuSelectionFromUser(menu);
	if (revision != m_revision) return;
	const auto index = static_cast<std::size_t>(id - wxID_HIGHEST - 1);
	if (index < kinds.size()) InsertDefault(kinds[index]);
}

void SoundEventListColumn::OnItemActivated(wxListEvent& evt)
{
	if (evt.GetIndex() < 0 || evt.GetIndex() >= m_list->GetItemCount()) return;
	SelectRow(evt.GetIndex());
	EditSelected();
}

void SoundEventListColumn::OnContextMenu(wxContextMenuEvent& evt)
{
	if (m_playing) return;
	wxPoint client_pos(10, 10);
	if (evt.GetPosition() != wxDefaultPosition)
	{
		client_pos = m_list->ScreenToClient(evt.GetPosition());
		int flags = 0;
		const long hit = m_list->HitTest(client_pos, flags);
		if (hit >= 0) SelectRow(hit);
		else if (m_list->GetFirstSelected() >= 0) m_list->Select(m_list->GetFirstSelected(), false);
	}

	wxMenu menu;
	const long sel = m_list->GetFirstSelected();
	const bool have_selection = sel >= 0;
	wxMenuItem* edit_item = menu.Append(wxID_EDIT, "Edit...");
	edit_item->Enable(have_selection);
	wxMenuItem* delete_item = menu.Append(wxID_DELETE, "Delete");
	delete_item->Enable(have_selection);
	wxMenuItem* up_item = menu.Append(wxID_UP, "Move Up");
	up_item->Enable(CanMove(sel, -1));
	wxMenuItem* down_item = menu.Append(wxID_DOWN, "Move Down");
	down_item->Enable(CanMove(sel, 1));
	menu.AppendSeparator();

	std::vector<SoundEventInsertKind> kinds;
	BuildInsertMenu(menu, kinds);

	const auto revision = m_revision;
	const int id = m_list->GetPopupMenuSelectionFromUser(menu, client_pos);
	if (revision != m_revision) return;
	switch (id)
	{
	case wxID_EDIT: EditSelected(); break;
	case wxID_DELETE: DeleteSelected(); break;
	case wxID_UP: MoveSelected(-1); break;
	case wxID_DOWN: MoveSelected(1); break;
	default:
		const auto index = static_cast<std::size_t>(id - wxID_HIGHEST - 1);
		if (index < kinds.size()) InsertDefault(kinds[index]);
	}
}
