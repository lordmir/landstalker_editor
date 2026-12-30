#include <misc/InputTableFrame.h>

#include <wx/button.h>
#include <wx/wupdlock.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/listbox.h>
#include <wx/panel.h>
#include <wx/scrolwin.h>
#include <wx/sizer.h>
#include <wx/spinctrl.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

#include <landstalker/misc/Labels.h>

namespace
{
	// Preserve every low nibble, including unusual combinations in custom scripts.
	const char* const DIRECTION_LABELS[] = {
		"None", "NW", "NE", "SE", "SW", "Up", "Down", "Left", "Right",
		"$03", "$07", "$0B", "$0C", "$0D", "$0E", "$0F" };
	constexpr uint8_t DIRECTION_BITS[] = { 0, 5, 9, 10, 6, 1, 2, 4, 8, 3, 7, 11, 12, 13, 14, 15 };
	constexpr uint8_t DIRECTION_MASK = 0x0F;

	// A/B/C occupy bits 4-6 (controls.inc: B=$10 C=$20 A=$40); bit 7 (Start) is the sequence-end
	// marker and never a button here.
	const char* const BUTTON_LABELS[3] = { "A", "B", "C" };
	constexpr uint8_t BUTTON_BITS[3] = { 0x40, 0x10, 0x20 };

	constexpr uint8_t SEQUENCE_END = 0x80;
	constexpr uint8_t HOLD_DURATION = 0xFE;
	constexpr int MAX_DURATION = 0xFD;
	// A duration byte of 0x80 is indistinguishable from a sequence-end marker to the engine's
	// sequence seek, so it is not a permitted value.
	constexpr int RESERVED_DURATION = 0x80;

	int DirectionToSelection(uint8_t buttons)
	{
		const uint8_t dir = buttons & DIRECTION_MASK;
		for (int i = 0; i < 16; ++i)
		{
			if (DIRECTION_BITS[i] == dir)
			{
				return i;
			}
		}
		return 0;
	}
}

InputTableFrame::InputTableFrame(wxWindow* parent, ImageList* imglst)
	: EditorFrame(parent, wxID_ANY, imglst)
{
	m_mgr.SetManagedWindow(this);

	// Left pane: the sequence list over a grid of management buttons (as in the entity editor).
	wxPanel* left = new wxPanel(this, wxID_ANY);
	m_left_pane = left;
	wxBoxSizer* lv = new wxBoxSizer(wxVERTICAL);
	m_seq_list = new wxListBox(left, wxID_ANY, wxDefaultPosition, wxDefaultSize, 0, nullptr, wxLB_SINGLE);
	lv->Add(m_seq_list, 1, wxEXPAND | wxALL, 3);

	wxGridSizer* buttons = new wxGridSizer(0, 2, 3, 3);
	m_add = new wxButton(left, wxID_ANY, "Add");
	m_remove = new wxButton(left, wxID_ANY, "Remove");
	m_move_up = new wxButton(left, wxID_ANY, "Move Up");
	m_move_down = new wxButton(left, wxID_ANY, "Move Down");
	for (auto* b : { m_add, m_remove, m_move_up, m_move_down })
	{
		buttons->Add(b, 0, wxEXPAND);
	}
	lv->Add(buttons, 0, wxEXPAND | wxALL, 3);
	left->SetSizer(lv);

	m_seq_list->Bind(wxEVT_LISTBOX, [this](wxCommandEvent&) { OnSequenceSelected(); });
	m_add->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnAddSequence(); });
	m_remove->SetToolTip("Remove the selected sequence if the remaining table covers all game references.");
	m_remove->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnRemoveSequence(); });
	m_move_up->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnMoveSequence(-1); });
	m_move_down->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnMoveSequence(1); });

	// Centre pane: an editable name field for the selected sequence over the line grid. The name
	// lives in the C_INPUT_SCRIPT labels; the field stays visible even when the left list is hidden
	// (the focused popup), so a sequence can be named there too.
	wxPanel* center = new wxPanel(this, wxID_ANY);
	wxBoxSizer* cv = new wxBoxSizer(wxVERTICAL);
	wxBoxSizer* name_row = new wxBoxSizer(wxHORIZONTAL);
	name_row->Add(new wxStaticText(center, wxID_ANY, "Name:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
	m_name = new wxTextCtrl(center, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
		wxTE_PROCESS_ENTER);
	name_row->Add(m_name, 1, wxALIGN_CENTER_VERTICAL);
	cv->Add(name_row, 0, wxEXPAND | wxALL, 4);

	m_lines = new wxScrolledWindow(center, wxID_ANY, wxDefaultPosition, wxDefaultSize,
		wxVSCROLL | wxHSCROLL | wxTAB_TRAVERSAL);
	m_lines->SetScrollRate(8, 16);
	cv->Add(m_lines, 1, wxEXPAND);
	center->SetSizer(cv);

	m_name->Bind(wxEVT_TEXT_ENTER, [this](wxCommandEvent&) { CommitName(); });
	m_name->Bind(wxEVT_KILL_FOCUS, [this](wxFocusEvent& e) { CommitName(); e.Skip(); });

	m_mgr.AddPane(left, wxAuiPaneInfo().Left().Caption("Sequences").MinSize(wxSize(180, -1))
		.BestSize(wxSize(220, -1)).CloseButton(false).Floatable(false).Resizable());
	m_mgr.AddPane(center, wxAuiPaneInfo().CenterPane());
	m_mgr.Update();
	RefreshButtons();
}

InputTableFrame::~InputTableFrame()
{
	ClearGameData();
	m_mgr.UnInit();
}

void InputTableFrame::ShowSequenceListPane(bool show)
{
	if (!m_left_pane)
	{
		return;
	}
	m_mgr.GetPane(m_left_pane).Show(show);
	m_mgr.Update();
}

bool InputTableFrame::Open(int sequence)
{
	if (!m_gd)
	{
		return false;
	}
	CommitPendingEdits();
	LoadFromData();
	if (sequence >= static_cast<int>(m_sequences.size()))
	{
		m_selected = -1;
		PopulateSequenceList();
		RebuildLines();
		RefreshButtons();
		return false;
	}
	if (sequence >= 0) m_selected = sequence;
	PopulateSequenceList();
	if (m_selected < 0 || m_selected >= static_cast<int>(m_sequences.size()))
	{
		m_selected = m_sequences.empty() ? -1 : 0;
	}
	SelectSequenceInList(m_selected);
	RebuildLines();
	RefreshButtons();
	return true;
}

void InputTableFrame::SetGameData(std::shared_ptr<Landstalker::GameData> gd)
{
	ClearGameData();
	if (gd && gd->GetSpriteData()) m_gd = gd;
}

void InputTableFrame::ClearGameData()
{
	m_gd.reset();
	m_loaded_bytes.clear();
	m_sequences.clear();
	m_rows.clear();
	m_selected = -1;
	UpdateNameField();
	if (m_seq_list)
	{
		m_seq_list->Clear();
	}
	if (m_lines)
	{
		m_lines->DestroyChildren();
		m_lines->SetSizer(nullptr);
	}
	RefreshButtons();
}

void InputTableFrame::CommitPendingEdits()
{
	if (!m_gd || m_selected < 0 || m_selected >= static_cast<int>(m_sequences.size()))
	{
		return;
	}
	if (m_loaded_bytes != m_gd->GetSpriteData()->GetInputPlayback()) return;
	CommitName(); // flush a name typed but not yet blurred
	// Pull any typed-but-not-blurred durations back out of the row controls, and fold in a
	// trailing blank line that was changed but not yet committed.
	auto& seq = m_sequences[m_selected];
	bool changed = false;
	for (std::size_t r = 0; r < seq.size() && r < m_rows.size(); ++r)
	{
		if (!m_rows[r].is_blank)
		{
			const auto line = ReadRow(m_rows[r]);
			if (seq[r].buttons != line.buttons || seq[r].duration != line.duration || seq[r].hold != line.hold)
			{
				seq[r] = line;
				changed = true;
			}
		}
	}
	if (!m_rows.empty() && m_rows.back().is_blank && !RowIsBlank(m_rows.back()))
	{
		OnLineEdited(m_rows.size() - 1);
		return;
	}
	if (changed) CommitToData();
}

void InputTableFrame::LoadFromData()
{
	m_sequences.clear();
	if (!m_gd)
	{
		return;
	}
	m_loaded_bytes = m_gd->GetSpriteData()->GetInputPlayback();
	const auto& bytes = m_loaded_bytes;
	Sequence current;
	std::size_t i = 0;
	while (i < bytes.size())
	{
		if (bytes[i] == SEQUENCE_END)
		{
			m_sequences.push_back(current);
			current.clear();
			++i;
			continue;
		}
		Line line;
		line.buttons = bytes[i] & 0x7F;
		const uint8_t dur = (i + 1 < bytes.size()) ? bytes[i + 1] : 0;
		if (dur == HOLD_DURATION)
		{
			line.hold = true;
			line.duration = 1;
		}
		else
		{
			line.duration = dur;
		}
		current.push_back(line);
		i += 2;
	}
	// A well-formed table ends on a 0x80, so anything left here is a stray unterminated tail.
	if (!current.empty())
	{
		m_sequences.push_back(current);
	}
}

void InputTableFrame::CommitToData()
{
	if (!m_gd)
	{
		return;
	}
	std::vector<uint8_t> bytes;
	for (const auto& seq : m_sequences)
	{
		for (const auto& line : seq)
		{
			bytes.push_back(line.buttons);
			bytes.push_back(line.hold ? HOLD_DURATION : line.duration);
		}
		bytes.push_back(SEQUENCE_END);
	}
	// A separate input-script popup can edit this table while this frame is hidden.
	if (bytes != m_loaded_bytes && m_loaded_bytes == m_gd->GetSpriteData()->GetInputPlayback())
	{
		m_gd->GetSpriteData()->SetInputPlayback(bytes);
		m_loaded_bytes = std::move(bytes);
	}
}

wxString InputTableFrame::DisplayName(int index)
{
	const auto label = Landstalker::Labels::Get(Landstalker::Labels::C_INPUT_SCRIPT, index);
	if (label && !label->empty())
	{
		return wxString(*label);
	}
	return wxString::Format("PlaybackScript%02d", index);
}

void InputTableFrame::CommitName()
{
	if (!m_name || !m_name->IsModified() || m_selected < 0 || m_selected >= static_cast<int>(m_sequences.size()))
	{
		return;
	}
	m_name->DiscardEdits();
	const wxString text = m_name->GetValue().Trim(true).Trim(false);
	if (text.empty())
	{
		UpdateNameField();
		return;
	}
	// No-op if unchanged (avoids marking labels dirty on every focus change).
	const auto current = Landstalker::Labels::Get(Landstalker::Labels::C_INPUT_SCRIPT, m_selected);
	if (current && *current == text.ToStdWstring())
	{
		return;
	}
	Landstalker::Labels::Update(Landstalker::Labels::C_INPUT_SCRIPT, m_selected, text.ToStdWstring());
	if (m_seq_list && m_selected < static_cast<int>(m_seq_list->GetCount()))
	{
		m_seq_list->SetString(m_selected, DisplayName(m_selected));
	}
}

void InputTableFrame::UpdateNameField()
{
	if (!m_name)
	{
		return;
	}
	if (m_selected < 0 || m_selected >= static_cast<int>(m_sequences.size()))
	{
		m_name->ChangeValue(wxEmptyString);
		m_name->SetHint(wxEmptyString);
		m_name->Enable(false);
		return;
	}
	m_name->Enable(true);
	// Show the custom label if set; otherwise leave the field empty with the generic name as a hint.
	const auto label = Landstalker::Labels::Get(Landstalker::Labels::C_INPUT_SCRIPT, m_selected);
	m_name->ChangeValue(label && !label->empty() ? wxString(*label) : wxString());
	m_name->SetHint(wxString::Format("PlaybackScript%02d", m_selected));
}

void InputTableFrame::PopulateSequenceList()
{
	if (!m_seq_list)
	{
		return;
	}
	m_populating = true;
	wxWindowUpdateLocker lock(m_seq_list);
	m_seq_list->Clear();
	for (std::size_t i = 0; i < m_sequences.size(); ++i)
	{
		m_seq_list->Append(DisplayName(static_cast<int>(i)));
	}
	m_populating = false;
}

void InputTableFrame::SelectSequenceInList(int index)
{
	if (!m_seq_list)
	{
		return;
	}
	m_populating = true;
	if (index >= 0 && index < static_cast<int>(m_seq_list->GetCount()))
	{
		m_seq_list->SetSelection(index);
		m_seq_list->EnsureVisible(index);
	}
	else
	{
		m_seq_list->SetSelection(wxNOT_FOUND);
	}
	m_populating = false;
}

bool InputTableFrame::CanRemoveSequence() const
{
	if (!m_gd || m_sequences.size() <= 1) return false;
	const auto& uses = m_gd->GetSpriteData()->GetInputPlaybackUses();
	return !uses || !Landstalker::InputPlayback::ValidateUses(*uses, m_sequences.size() - 1);
}

void InputTableFrame::RefreshButtons()
{
	const bool has_data = m_gd != nullptr;
	const bool has_sel = has_data && m_selected >= 0 && m_selected < static_cast<int>(m_sequences.size());
	if (m_add) m_add->Enable(has_data);
	if (m_remove) m_remove->Enable(has_sel && CanRemoveSequence());
	if (m_move_up) m_move_up->Enable(has_sel && m_selected > 0);
	if (m_move_down) m_move_down->Enable(has_sel && m_selected < static_cast<int>(m_sequences.size()) - 1);
}

void InputTableFrame::OnSequenceSelected()
{
	if (m_populating)
	{
		return;
	}
	const int row = m_seq_list->GetSelection();
	if (row == m_selected || row < 0 || row >= static_cast<int>(m_sequences.size())) return;
	CommitPendingEdits();
	m_selected = row;
	RebuildLines();
	RefreshButtons();
}

void InputTableFrame::OnAddSequence()
{
	if (!m_gd)
	{
		return;
	}
	CommitPendingEdits();
	m_sequences.push_back({Line{}});
	CommitToData();
	m_selected = static_cast<int>(m_sequences.size()) - 1;
	PopulateSequenceList();
	SelectSequenceInList(m_selected);
	RebuildLines();
	RefreshButtons();
}

void InputTableFrame::OnRemoveSequence()
{
	if (!m_gd || m_selected < 0 || m_selected >= static_cast<int>(m_sequences.size()))
	{
		return;
	}
	if (!CanRemoveSequence()) return;
	m_sequences.erase(m_sequences.begin() + m_selected);
	CommitToData();
	if (m_selected >= static_cast<int>(m_sequences.size()))
	{
		m_selected = static_cast<int>(m_sequences.size()) - 1;
	}
	PopulateSequenceList();
	SelectSequenceInList(m_selected);
	RebuildLines();
	RefreshButtons();
}

void InputTableFrame::OnMoveSequence(int delta)
{
	if (!m_gd || m_selected < 0)
	{
		return;
	}
	const int target = m_selected + delta;
	if (target < 0 || target >= static_cast<int>(m_sequences.size()))
	{
		return;
	}
	CommitPendingEdits();
	std::swap(m_sequences[m_selected], m_sequences[target]);
	m_selected = target;
	CommitToData();
	PopulateSequenceList();
	SelectSequenceInList(m_selected);
	RebuildLines();
	RefreshButtons();
}

void InputTableFrame::RebuildLines()
{
	UpdateNameField(); // keep the name field in step with the selected sequence
	if (!m_lines)
	{
		return;
	}
	wxWindowUpdateLocker lock(m_lines);
	m_rows.clear();
	m_lines->DestroyChildren();

	if (m_selected < 0 || m_selected >= static_cast<int>(m_sequences.size()))
	{
		m_lines->SetSizer(nullptr);
		m_lines->Layout();
		return;
	}

	auto* top = new wxBoxSizer(wxVERTICAL);
	auto* grid = new wxFlexGridSizer(8, wxSize(6, 4));

	// Header row: #, Direction, A, B, C, Duration, Hold, (delete).
	grid->Add(new wxStaticText(m_lines, wxID_ANY, "#"), 0, wxALIGN_CENTER);
	grid->Add(new wxStaticText(m_lines, wxID_ANY, "Direction"), 0, wxALIGN_CENTER);
	for (int k = 0; k < 3; ++k)
	{
		grid->Add(new wxStaticText(m_lines, wxID_ANY, BUTTON_LABELS[k]), 0, wxALIGN_CENTER);
	}
	grid->Add(new wxStaticText(m_lines, wxID_ANY, "Duration"), 0, wxALIGN_CENTER);
	grid->Add(new wxStaticText(m_lines, wxID_ANY, "Hold"), 0, wxALIGN_CENTER);
	grid->Add(new wxStaticText(m_lines, wxID_ANY, wxEmptyString), 0);

	const Sequence& seq = m_sequences[m_selected];
	const std::size_t total = seq.size() + 1; // committed lines plus the trailing blank
	for (std::size_t r = 0; r < total; ++r)
	{
		AddLine(grid, r);
	}

	UpdateLineButtons();
	top->Add(grid, 0, wxALL, 8);
	m_lines->SetSizer(top);
	m_lines->FitInside();
	m_lines->Layout();
}

void InputTableFrame::AddLine(wxSizer* grid, std::size_t r)
{
	wxArrayString dir_choices;
	for (const char* label : DIRECTION_LABELS)
	{
		dir_choices.Add(label);
	}

	const Sequence& seq = m_sequences[m_selected];
	const bool blank = (r == seq.size());
	const Line line = blank ? Line{} : seq[r];

	LineRow lr;
	lr.is_blank = blank;
	lr.prev_duration = line.duration;

	// An unmodified blank line is marked "*"; committed lines show their index.
	lr.number = new wxStaticText(m_lines, wxID_ANY,
		blank ? wxString("*") : wxString::Format("%u", static_cast<unsigned>(r)));
	grid->Add(lr.number, 0, wxALIGN_CENTER);

	auto* dir = new wxChoice(m_lines, wxID_ANY, wxDefaultPosition, wxDefaultSize, dir_choices);
	dir->SetSelection(DirectionToSelection(line.buttons));
	dir->Bind(wxEVT_CHOICE, [this, r](wxCommandEvent&) { OnLineEdited(r); });
	lr.direction = dir;
	grid->Add(dir, 0, wxALIGN_CENTER);

	for (int k = 0; k < 3; ++k)
	{
		auto* cb = new wxCheckBox(m_lines, wxID_ANY, wxEmptyString);
		cb->SetValue((line.buttons & BUTTON_BITS[k]) != 0);
		cb->Bind(wxEVT_CHECKBOX, [this, r](wxCommandEvent&) { OnLineEdited(r); });
		lr.buttons[k] = cb;
		grid->Add(cb, 0, wxALIGN_CENTER);
	}

	auto* sp = new wxSpinCtrl(m_lines, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
		wxSP_ARROW_KEYS, 1, MAX_DURATION, line.duration);
	sp->Enable(!line.hold);
	lr.duration = sp;
	grid->Add(sp, 0, wxALIGN_CENTER);

	auto* hb = new wxCheckBox(m_lines, wxID_ANY, wxEmptyString);
	hb->SetValue(line.hold);
	hb->Bind(wxEVT_CHECKBOX, [this, r](wxCommandEvent&) { OnLineEdited(r); });
	lr.hold = hb;
	grid->Add(hb, 0, wxALIGN_CENTER);

	sp->Bind(wxEVT_SPINCTRL, [this, r](wxSpinEvent&) { OnLineEdited(r); });
	sp->Bind(wxEVT_KILL_FOCUS, [this, r](wxFocusEvent& e) {
		e.Skip();
		// Clicking Add also moves focus. Let the button commit the blank row once.
		if (r < m_rows.size() && m_rows[r].is_blank && e.GetWindow() == m_rows[r].del) return;
		OnLineEdited(r);
	});
	lr.del = new wxButton(m_lines, wxID_ANY, blank ? "Add" : "Delete", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT);
	lr.del->Bind(wxEVT_BUTTON, [this, r](wxCommandEvent&) {
		if (r >= m_rows.size()) return;
		if (m_rows[r].is_blank) OnLineEdited(r, true);
		else OnDeleteLine(r);
	});
	grid->Add(lr.del, 0, wxALIGN_CENTER);
	m_rows.push_back(lr);
}

void InputTableFrame::UpdateLineButtons()
{
	const auto& seq = m_sequences[m_selected];
	const bool held = !seq.empty() && seq.back().hold;
	for (std::size_t i = 0; i < m_rows.size(); ++i)
	{
		auto& row = m_rows[i];
		const bool enabled = !row.is_blank || !held;
		row.direction->Enable(enabled);
		for (auto* button : row.buttons) button->Enable(enabled);
		row.duration->Enable(enabled && !row.hold->GetValue());
		row.hold->Enable(enabled && i + 1 >= seq.size());
		row.del->Enable(row.is_blank ? !held : seq.size() > 1);
	}
}

InputTableFrame::Line InputTableFrame::ReadRow(const LineRow& row) const
{
	Line line;
	if (row.direction)
	{
		const int sel = row.direction->GetSelection();
		line.buttons |= DIRECTION_BITS[(sel >= 0 && sel < 16) ? sel : 0];
	}
	for (int k = 0; k < 3; ++k)
	{
		if (row.buttons[k] && row.buttons[k]->GetValue())
		{
			line.buttons |= BUTTON_BITS[k];
		}
	}
	line.hold = row.hold && row.hold->GetValue();
	int value = row.duration->GetValue();
	if (value == RESERVED_DURATION) value += value >= row.prev_duration ? 1 : -1;
	line.duration = static_cast<uint8_t>(value);
	return line;
}

bool InputTableFrame::RowIsBlank(const LineRow& row) const
{
	const Line line = ReadRow(row);
	return line.buttons == 0 && !line.hold && line.duration == 1;
}

void InputTableFrame::OnLineEdited(std::size_t row, bool explicit_add)
{
	if (!m_gd || m_selected < 0 || row >= m_rows.size())
	{
		return;
	}
	LineRow& lr = m_rows[row];
	const auto& seq = m_sequences[m_selected];
	if (lr.is_blank && !seq.empty() && seq.back().hold) return;
	// A held line ignores its duration, so grey the spin out to match.
	if (lr.duration && lr.hold)
	{
		lr.duration->Enable(!lr.hold->GetValue());
	}
	// 0x80 is reserved (it reads as a sequence-end marker), so step over it in whichever
	// direction the value was moving.
	if (lr.duration)
	{
		int value = lr.duration->GetValue();
		if (value == RESERVED_DURATION)
		{
			value = (value >= lr.prev_duration) ? RESERVED_DURATION + 1 : RESERVED_DURATION - 1;
			lr.duration->SetValue(value);
		}
		lr.prev_duration = value;
	}

	if (lr.is_blank)
	{
		if (!explicit_add && RowIsBlank(lr))
		{
			return; // untouched blank - never committed
		}
		// Promote the row before focus events can re-enter. Keep all existing controls alive.
		wxWindowUpdateLocker lock(m_lines);
		lr.is_blank = false;
		lr.number->SetLabel(wxString::Format("%u", static_cast<unsigned>(row)));
		lr.del->SetLabel("Delete");
		m_sequences[m_selected].push_back(ReadRow(lr));
		AddLine(lr.number->GetContainingSizer(), row + 1);
		m_lines->FitInside();
		m_lines->Layout();
		UpdateLineButtons();
		CommitToData();
		return;
	}

	if (row < m_sequences[m_selected].size())
	{
		const bool held = m_sequences[m_selected][row].hold;
		m_sequences[m_selected][row] = ReadRow(lr);
		if (held != lr.hold->GetValue()) UpdateLineButtons();
		CommitToData();
	}
}

void InputTableFrame::OnDeleteLine(std::size_t row)
{
	if (!m_gd || m_selected < 0)
	{
		return;
	}
	auto& seq = m_sequences[m_selected];
	if (row >= m_rows.size() || row >= seq.size() || seq.size() <= 1)
	{
		return;
	}
	seq.erase(seq.begin() + row);
	CommitToData();
	m_rows.clear(); // Ignore focus events from the old row indices until the button handler returns.
	CallAfter([this] { if (m_gd && m_rows.empty()) RebuildLines(); });
}
