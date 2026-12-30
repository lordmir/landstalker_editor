#include <rooms/RoomActionAddDialog.h>

#include <wx/choice.h>
#include <wx/sizer.h>
#include <wx/stattext.h>

#include <landstalker/main/RoomData.h>
#include <landstalker/misc/Labels.h>
#include <landstalker/misc/Utils.h>
#include <misc/LookupChoiceControl.h>

RoomActionAddDialog::RoomActionAddDialog(wxWindow* parent, std::shared_ptr<Landstalker::GameData> gd,
	int default_room)
	: wxDialog(parent, wxID_ANY, "Add Room Action", wxDefaultPosition, wxSize(360, -1))
{
	// Room choices are built in id order, so the list index IS the room number (GetValue reads it back
	// directly). The hex prefix lets the dropdown filter numerically as well as by name.
	wxArrayString room_choices;
	if (gd && gd->GetRoomData())
	{
		const auto count = gd->GetRoomData()->GetRoomCount();
		for (std::size_t i = 0; i < count; ++i)
		{
			room_choices.Add(wxString::Format("%03X: %s", static_cast<unsigned>(i),
				wxString::FromUTF8(Landstalker::wstr_to_utf8(
					gd->GetRoomData()->GetRoomDisplayName(static_cast<uint16_t>(i))))));
		}
	}
	// The BGM Labels category is sparse, so remember each row's real id for GetValue().
	wxArrayString bgm_choices;
	for (const auto& kv : Landstalker::Labels::GetCategory(Landstalker::Labels::C_BGMS))
	{
		m_bgm_ids.push_back(kv.first);
		bgm_choices.Add(wxString::Format("%02X: %s", static_cast<unsigned>(kv.first), wxString(kv.second)));
	}

	auto* sizer = new wxBoxSizer(wxVERTICAL);
	auto* grid = new wxFlexGridSizer(2, 4, 4);
	grid->AddGrowableCol(1, 1);

	grid->Add(new wxStaticText(this, wxID_ANY, "Key:"), 0, wxALIGN_CENTER_VERTICAL);
	m_type = new wxChoice(this, wxID_ANY);
	m_type->Append("Current Room");
	m_type->Append("Original Room");
	m_type->Append("BGM");
	m_type->SetSelection(0);
	grid->Add(m_type, 1, wxEXPAND);

	grid->Add(new wxStaticText(this, wxID_ANY, "Value:"), 0, wxALIGN_CENTER_VERTICAL);
	// All pickers share the value cell; only the one matching the Key choice is shown at a time.
	auto* holder = new wxBoxSizer(wxHORIZONTAL);
	m_room_pick = new LookupChoiceControl(this, wxID_ANY,
		room_choices.IsEmpty() ? wxString() : room_choices[0], room_choices);
	m_original_pick = new LookupChoiceControl(this, wxID_ANY,
		room_choices.IsEmpty() ? wxString() : room_choices[0], room_choices);
	m_original_pick->SetToolTip("Room requested before flag-dependent transitions. This action can affect multiple variants.");
	m_bgm_pick = new LookupChoiceControl(this, wxID_ANY,
		bgm_choices.IsEmpty() ? wxString() : bgm_choices[0], bgm_choices);
	holder->Add(m_room_pick, 1, wxEXPAND);
	holder->Add(m_original_pick, 1, wxEXPAND);
	m_original_pick->Hide();
	m_bgm_pick->Hide();
	holder->Add(m_bgm_pick, 1, wxEXPAND);
	grid->Add(holder, 1, wxEXPAND);

	sizer->Add(grid, 0, wxEXPAND | wxALL, 8);
	sizer->Add(CreateStdDialogButtonSizer(wxOK | wxCANCEL), 0, wxEXPAND | wxALL, 8);
	SetSizerAndFit(sizer);

	if (default_room >= 0 && default_room < static_cast<int>(room_choices.GetCount()))
	{
		m_room_pick->SetSelection(default_room);
		const auto origins = gd->GetRoomData()->GetWarpList().GetPossibleOriginalRooms(default_room);
		// GetOriginalRoomNum uses the last matching destination in the transition table.
		const int original = origins.size() > 1 ? origins[1] : default_room;
		m_original_pick->SetSelection(original < static_cast<int>(room_choices.size()) ? original : default_room);
	}

	m_type->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { UpdateVisibility(); });
	// Commit whatever text is in the active picker before the modal returns (mirrors the shop picker).
	Bind(wxEVT_BUTTON, [this](wxCommandEvent& e)
	{
		auto* picker = ActivePicker();
		if (!picker->CommitPendingSelection() || GetValue() == wxNOT_FOUND)
		{
			picker->SetFocus();
			return;
		}
		e.Skip();
	}, wxID_OK);
	UpdateVisibility();
}

LookupChoiceControl* RoomActionAddDialog::ActivePicker() const
{
	switch (m_type->GetSelection())
	{
	case 1: return m_original_pick;
	case 2: return m_bgm_pick;
	default: return m_room_pick;
	}
}

int RoomActionAddDialog::GetValue() const
{
	auto* picker = ActivePicker();
	const int idx = picker->GetSelection();
	if (picker != m_bgm_pick) return idx;
	return idx >= 0 && idx < static_cast<int>(m_bgm_ids.size()) ? m_bgm_ids[idx] : wxNOT_FOUND;
}

std::optional<std::string> RoomActionAddDialog::AddTo(Landstalker::RoomActionTable& table) const
{
	const int value = GetValue();
	if (value == wxNOT_FOUND) return std::nullopt;
	if (ActivePicker() == m_bgm_pick) return table.AddBgmBranch(value);
	if (ActivePicker() == m_original_pick) return table.AddOriginalRoomBranch(value);
	return table.AddRoomBranch(value);
}

void RoomActionAddDialog::UpdateVisibility()
{
	auto* active = ActivePicker();
	for (auto* picker : {m_room_pick, m_original_pick, m_bgm_pick}) picker->Show(picker == active);
	FindWindow(wxID_OK)->Enable(active->GetCount() != 0);
	Layout();
}
