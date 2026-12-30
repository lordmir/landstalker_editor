#include <rooms/RoomShopDialog.h>

#include <algorithm>
#include <cmath>

#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/listbox.h>
#include <wx/msgdlg.h>
#include <wx/wupdlock.h>
#include <wx/panel.h>
#include <wx/sizer.h>
#include <wx/spinctrl.h>
#include <wx/stattext.h>

#include <landstalker/main/RoomData.h>
#include <landstalker/main/ScriptData.h>
#include <landstalker/main/StringData.h>
#include <landstalker/misc/Utils.h>
#include <landstalker/script/ScriptTable.h>
#include <misc/LookupChoiceControl.h>

using Landstalker::ScriptTable::Shop;
using Landstalker::ScriptTable::Item;

namespace
{
	// The shop markup byte encodes a percentage in 1/16 steps offset by -100% (16 == 0%). These
	// mirror the conversions the main script-table editor uses.
	double MarkupToPercent(uint8_t markup) { return static_cast<double>(markup) / 0.16 - 100.0; }
	uint8_t PercentToMarkup(double percent)
	{
		const long v = std::lround((percent + 100.0) * 0.16);
		return static_cast<uint8_t>(std::clamp<long>(v, 0, 255));
	}

	wxString ItemLabel(const std::shared_ptr<Landstalker::GameData>& gd, int item_id)
	{
		wxString name;
		if (gd && gd->GetStringData())
		{
			name = wxString::FromUTF8(Landstalker::wstr_to_utf8(gd->GetStringData()->GetItemDisplayName(item_id)));
		}
		return wxString::Format("Item %02X: %s", static_cast<unsigned>(item_id), name);
	}
}

wxArrayString RoomShopSettings::SaleFlags()
{
	wxArrayString choices;
	choices.reserve(2049);
	choices.Add("<NONE>");
	for (int id = 0; id < 2048; ++id)
		choices.Add(Landstalker::ScriptData::GetFlagDisplayName(id));
	return choices;
}

wxArrayString RoomShopSettings::Locations(const Landstalker::StringData& strings)
{
	wxArrayString choices;
	choices.Add("<NONE>");
	// The game indexes the combined item and menu string table with one byte.
	// Include the ID so identical names remain distinct in the searchable list.
	const auto items = strings.GetItemNameCount();
	const auto count = std::min<std::size_t>(items + strings.GetMenuStrCount(), 0xFF);
	for (std::size_t i = 0; i < count; ++i)
	{
		const wxString text(i < items ? strings.GetItemName(i) : strings.GetMenuStr(i - items));
		choices.Add(wxString::Format("[%02X] %s", static_cast<unsigned>(i), text));
	}
	return choices;
}

void RoomShopSettings::SetMapString(Landstalker::StringData& strings, uint16_t room, uint8_t id)
{
	if (strings.GetMapLocation(room) == id) return;
	// 0xFF means no position and is rejected when adding a location.
	const auto position = strings.GetMapPosition(room);
	strings.SetMapLocation(room, id, position == 0xFF ? 0 : position);
}

RoomShopDialog::RoomShopDialog(wxWindow* parent, std::shared_ptr<Landstalker::GameData> gd, int room)
	: wxDialog(parent, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(900, 640),
		wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
	m_gd(std::move(gd)),
	m_room(room)
{
	wxString name;
	if (m_gd && m_gd->GetRoomData() && room >= 0 && room < static_cast<int>(m_gd->GetRoomData()->GetRoomCount()))
	{
		name = wxString::FromUTF8(Landstalker::wstr_to_utf8(
			m_gd->GetRoomData()->GetRoomDisplayName(static_cast<uint16_t>(room))));
	}
	SetTitle(wxString::Format("Shop - Room %d %s", room, name));

	auto* sizer = new wxBoxSizer(wxVERTICAL);
	// Room metadata is independent of the selected script and of assembly support.
	if (m_gd && m_gd->GetRoomData() && room >= 0 && room < static_cast<int>(m_gd->GetRoomData()->GetRoomCount()))
	{
		const auto rooms = m_gd->GetRoomData();
		const auto strings = m_gd->GetStringData();
		const auto id = static_cast<uint16_t>(room);
		auto* fields = new wxFlexGridSizer(4, FromDIP(5), FromDIP(8));
		fields->AddGrowableCol(1);
		fields->AddGrowableCol(3);
		auto* shop = new wxCheckBox(this, wxID_ANY, "Enable Shop Script Events");
		shop->SetValue(rooms->IsShop(id));
		shop->Bind(wxEVT_CHECKBOX, [rooms, id](wxCommandEvent& event) { rooms->SetShop(id, event.IsChecked()); });
		fields->Add(shop, 0, wxALIGN_CENTER_VERTICAL);
		fields->AddSpacer(0);

		auto add_choice = [this, fields](const wxString& label, const wxArrayString& choices,
			int selection, auto apply)
		{
			fields->Add(new wxStaticText(this, wxID_ANY, label), 0, wxALIGN_CENTER_VERTICAL);
			auto* control = new LookupChoiceControl(this, wxID_ANY, wxEmptyString, choices);
			if (selection < static_cast<int>(choices.size()))
				control->SetSelection(selection);
			else
				control->ChangeValue(wxString::Format("[%d] (unavailable)", selection - 1));
			control->Bind(wxEVT_CHOICE, [apply](wxCommandEvent& event) {
				if (event.GetInt() >= 0) apply(event.GetInt() - 1);
			});
			fields->Add(control, 1, wxEXPAND);
			return control;
		};
		const auto locations = strings ? RoomShopSettings::Locations(*strings) : wxArrayString();
		if (strings)
		{
			const auto map = strings->GetMapLocation(id);
			m_map_string = add_choice("Island Location String", locations, map == 0xFF ? 0 : map + 1,
				[strings, id](int value) { RoomShopSettings::SetMapString(*strings, id, static_cast<uint8_t>(value)); });
		}
		const auto flag = rooms->GetLifestockSaleFlag(id);
		m_sale_flag = add_choice("Lifestock Sale Flag", RoomShopSettings::SaleFlags(),
			flag == 0xFFFF ? 0 : flag + 1, [rooms, id](int value) {
				if (value < 0) rooms->ClearLifestockSaleFlag(id);
				else rooms->SetLifestockSaleFlag(id, static_cast<uint16_t>(value));
			});
		if (strings)
		{
			const auto save = strings->GetSaveLocation(id);
			m_save_string = add_choice("Save Location String", locations, save == 0xFF ? 0 : save + 1,
				[strings, id](int value) { strings->SetSaveLocation(id, static_cast<uint8_t>(value)); });
		}
		sizer->Add(fields, 0, wxEXPAND | wxALL, FromDIP(8));
	}
	auto* top = new wxBoxSizer(wxHORIZONTAL);

	// Left: the room's shop + custom item entries, with add/remove.
	auto* left = new wxBoxSizer(wxVERTICAL);
	left->Add(new wxStaticText(this, wxID_ANY, "Entries:"), 0, wxBOTTOM, 2);
	m_list = new wxListBox(this, wxID_ANY, wxDefaultPosition, wxSize(210, -1));
	left->Add(m_list, 1, wxEXPAND);
	m_add_shop = new wxButton(this, wxID_ANY, "Add Shop");
	m_add_item = new wxButton(this, wxID_ANY, "Add Item...");
	m_remove = new wxButton(this, wxID_ANY, "Remove");
	left->Add(m_add_shop, 0, wxEXPAND | wxTOP, 3);
	left->Add(m_add_item, 0, wxEXPAND | wxTOP, 2);
	left->Add(m_remove, 0, wxEXPAND | wxTOP, 2);
	top->Add(left, 0, wxEXPAND | wxRIGHT, 6);

	// Right: context controls above the shared action-script tree editor.
	auto* right = new wxBoxSizer(wxVERTICAL);

	m_shop_panel = new wxPanel(this, wxID_ANY);
	auto* shop_sizer = new wxBoxSizer(wxHORIZONTAL);
	shop_sizer->Add(new wxStaticText(m_shop_panel, wxID_ANY, "Markup %:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(6));
	m_markup = new wxSpinCtrlDouble(m_shop_panel, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
		wxSP_ARROW_KEYS, -100.0, 1493.75, 0.0, 6.25);
	shop_sizer->Add(m_markup, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(16));
	shop_sizer->Add(new wxStaticText(m_shop_panel, wxID_ANY, "Lifestock Markup %:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(6));
	m_lifestock_markup = new wxSpinCtrlDouble(m_shop_panel, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
		wxSP_ARROW_KEYS, -100.0, 1493.75, 0.0, 6.25);
	shop_sizer->Add(m_lifestock_markup, 0, wxALIGN_CENTER_VERTICAL);
	m_markup->SetDigits(2);
	m_lifestock_markup->SetDigits(2);
	m_shop_panel->SetSizer(shop_sizer);
	right->Add(m_shop_panel, 0, wxEXPAND | wxBOTTOM, 4);

	m_item_panel = new wxPanel(this, wxID_ANY);
	auto* item_sizer = new wxBoxSizer(wxHORIZONTAL);
	m_item_label = new wxStaticText(m_item_panel, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxST_ELLIPSIZE_END);
	item_sizer->Add(m_item_label, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);
	m_extra_check = new wxCheckBox(m_item_panel, wxID_ANY, "Additional data word:");
	item_sizer->Add(m_extra_check, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 3);
	m_extra_data = new wxSpinCtrl(m_item_panel, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
		wxSP_ARROW_KEYS, 0, 0xFFFF, 0);
	m_extra_data->SetBase(16);
	item_sizer->Add(m_extra_data, 0);
	m_item_panel->SetSizer(item_sizer);
	right->Add(m_item_panel, 0, wxEXPAND | wxBOTTOM, 4);

	// The tree builder traverses all four script tables and their function pools.
	// ROM-only projects can provide the records without assembly functions.
	auto sd = m_gd ? m_gd->GetScriptData() : nullptr;
	m_can_edit_scripts = sd && sd->HasTables() && sd->GetShopTablesError().empty() && sd->GetShopTable() && sd->GetItemTable() &&
		sd->GetCharTable() && sd->GetCutsceneTable() && sd->GetShopFuncs() &&
		sd->GetItemFuncs() && sd->GetCharFuncs() && sd->GetCutsceneFuncs();
	if (!m_can_edit_scripts)
		right->Add(new wxStaticText(this, wxID_ANY, "Shop scripts require an assembly project with valid shop tables."), 0, wxALL, 6);
	m_shop_panel->Enable(m_can_edit_scripts);
	m_item_panel->Enable(m_can_edit_scripts);
	m_tree = new ScriptTableTreeEditorCtrl(this, nullptr, false);
	m_tree->SetGameData(m_gd);
	right->Add(m_tree, 1, wxEXPAND);
	top->Add(right, 1, wxEXPAND);

	sizer->Add(top, 1, wxEXPAND | wxALL, 6);
	// The shared script editor writes directly to game data, including shared functions.
	auto* footer = new wxBoxSizer(wxHORIZONTAL);
	footer->Add(new wxStaticText(this, wxID_ANY, "Changes are applied immediately."), 1, wxALIGN_CENTER_VERTICAL);
	footer->Add(new wxButton(this, wxID_CANCEL, "Close"));
	sizer->Add(footer, 0, wxEXPAND | wxALL, 6);
	SetSizer(sizer);
	SetMinClientSize(FromDIP(wxSize(760, 460)));

	m_list->Bind(wxEVT_LISTBOX, [this](wxCommandEvent&) { OnListSelect(); });
	m_add_shop->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnAddShop(); });
	m_add_item->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnAddItem(); });
	m_remove->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnRemove(); });
	m_markup->Bind(wxEVT_SPINCTRLDOUBLE, [this](wxSpinDoubleEvent&) { SaveFields(); });
	m_lifestock_markup->Bind(wxEVT_SPINCTRLDOUBLE, [this](wxSpinDoubleEvent&) { SaveFields(); });
	m_extra_check->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { SaveFields(); });
	m_extra_data->Bind(wxEVT_SPINCTRL, [this](wxSpinEvent&) { SaveFields(); });

	Rebuild();
}

int RoomShopDialog::RoomShopIndex() const
{
	auto sd = m_gd ? m_gd->GetScriptData() : nullptr;
	auto shops = sd ? sd->GetShopTable() : nullptr;
	if (shops)
	{
		for (int i = 0; i < static_cast<int>(shops->size()); ++i)
		{
			if (shops->at(i).room == m_room) return i;
		}
	}
	return -1;
}

bool RoomShopDialog::HasItem(int item_id) const
{
	auto sd = m_gd ? m_gd->GetScriptData() : nullptr;
	auto items = sd ? sd->GetItemTable() : nullptr;
	if (items)
	{
		for (const auto& it : *items)
		{
			if (static_cast<int>(it.shop) == m_room && static_cast<int>(it.item) == item_id) return true;
		}
	}
	return false;
}

void RoomShopDialog::Rebuild(int select_row)
{
	wxWindowUpdateLocker lock(m_list);
	m_entries.clear();
	m_list->Clear();
	auto sd = m_gd ? m_gd->GetScriptData() : nullptr;
	if (sd && sd->GetShopTablesError().empty())
	{
		const int shop_idx = RoomShopIndex();
		if (shop_idx >= 0)
		{
			m_entries.push_back({ ScriptTableTreeCategory::SHOP, shop_idx });
			m_list->Append(wxString::Format("Shop (Room %d)", m_room));
		}
		auto items = sd->GetItemTable();
		if (items)
		{
			for (int i = 0; i < static_cast<int>(items->size()); ++i)
			{
				if (static_cast<int>(items->at(i).shop) == m_room)
				{
					m_entries.push_back({ ScriptTableTreeCategory::ITEM, i });
					m_list->Append(ItemLabel(m_gd, items->at(i).item));
				}
			}
		}
	}
	if (!m_entries.empty())
		m_list->SetSelection(std::clamp(select_row, 0, static_cast<int>(m_entries.size()) - 1));
	ShowSelected();
	UpdateButtons();
}

bool RoomShopDialog::Valid(const Entry& e) const
{
	auto sd = m_gd ? m_gd->GetScriptData() : nullptr;
	if (!sd || e.index < 0) return false;
	const auto index = static_cast<std::size_t>(e.index);
	if (e.category == ScriptTableTreeCategory::SHOP)
	{
		auto shops = sd->GetShopTable();
		return shops && index < shops->size() && (*shops)[index].room == m_room;
	}
	auto items = sd->GetItemTable();
	return items && index < items->size() && (*items)[index].shop == m_room;
}

void RoomShopDialog::ShowSelected()
{
	const int row = m_list->GetSelection();
	if (row < 0 || row >= static_cast<int>(m_entries.size()) || !Valid(m_entries[row]))
	{
		FinishEntry(true);
		m_tree->Hide();
		m_shop_panel->Hide();
		m_item_panel->Hide();
		Layout();
		return;
	}
	const Entry e = m_entries[row];
	if (m_current && m_current->category == e.category && m_current->index == e.index) return;
	FinishEntry(false);
	m_tree->Show(m_can_edit_scripts);
	if (m_can_edit_scripts) m_tree->Open(e.category, e.index);
	auto sd = m_gd->GetScriptData();
	if (e.category == ScriptTableTreeCategory::SHOP)
	{
		const auto& shop = sd->GetShopTable()->at(e.index);
		m_markup->SetValue(MarkupToPercent(shop.markup));
		m_lifestock_markup->SetValue(MarkupToPercent(shop.lifestock_markup));
		m_shop_panel->Show(true);
		m_item_panel->Show(false);
	}
	else
	{
		const auto& item = sd->GetItemTable()->at(e.index);
		m_item_label->SetLabel(ItemLabel(m_gd, item.item));
		m_extra_check->SetValue(item.other.has_value());
		m_extra_data->Enable(item.other.has_value());
		m_extra_data->SetValue(static_cast<int>(item.other.value_or(0)));
		m_shop_panel->Show(false);
		m_item_panel->Show(true);
	}
	m_current = e;
	Layout();
}

void RoomShopDialog::UpdateButtons()
{
	auto sd = m_gd ? m_gd->GetScriptData() : nullptr;
	const bool ready = sd && sd->GetShopTablesError().empty() && m_gd->GetRoomData() &&
		m_room >= 0 && m_room < static_cast<int>(m_gd->GetRoomData()->GetRoomCount());
	m_add_shop->Enable(ready && m_can_edit_scripts && RoomShopIndex() < 0);
	m_add_item->Enable(ready && m_can_edit_scripts && m_gd->GetStringData());
	m_remove->Enable(m_can_edit_scripts && m_current.has_value());
}

void RoomShopDialog::OnListSelect()
{
	ShowSelected();
	UpdateButtons();
}

void RoomShopDialog::OnAddShop()
{
	auto sd = m_gd ? m_gd->GetScriptData() : nullptr;
	if (!sd || !m_add_shop->IsEnabled() || RoomShopIndex() >= 0)
	{
		return;
	}
	FinishEntry(true);
	Shop shop{};
	shop.room = static_cast<uint16_t>(m_room);
	shop.markup = 16;           // 0% by default
	shop.lifestock_markup = 16;
	sd->GetShopTable()->push_back(shop);
	Rebuild(0); // the shop is always the first row
}

void RoomShopDialog::OnAddItem()
{
	auto sd = m_gd ? m_gd->GetScriptData() : nullptr;
	if (!sd || !m_add_item->IsEnabled())
	{
		return;
	}
	// Pick the item from a searchable name dropdown (choice index == item id).
	wxArrayString choices;
	auto strd = m_gd->GetStringData();
	for (std::size_t i = 0; strd && i < 0xFF && i < strd->GetItemNameCount(); ++i)
	{
		choices.Add(wxString::Format("%02X: %s", static_cast<unsigned>(i),
			wxString::FromUTF8(Landstalker::wstr_to_utf8(strd->GetItemDisplayName(static_cast<int>(i))))));
	}
	if (choices.IsEmpty())
	{
		return;
	}
	wxDialog picker(this, wxID_ANY, "Add Custom Item", wxDefaultPosition, wxSize(320, -1));
	auto* ps = new wxBoxSizer(wxVERTICAL);
	ps->Add(new wxStaticText(&picker, wxID_ANY, "Item:"), 0, wxLEFT | wxTOP, 8);
	auto* pick = new LookupChoiceControl(&picker, wxID_ANY, choices[0], choices);
	ps->Add(pick, 0, wxEXPAND | wxALL, 8);
	ps->Add(picker.CreateStdDialogButtonSizer(wxOK | wxCANCEL), 0, wxEXPAND | wxALL, 8);
	picker.SetSizerAndFit(ps);
	picker.Bind(wxEVT_BUTTON, [pick](wxCommandEvent& e)
	{
		if (pick->CommitPendingSelection() && pick->GetSelection() >= 0) e.Skip();
		else pick->SetFocus();
	}, wxID_OK);
	if (picker.ShowModal() != wxID_OK)
	{
		return;
	}
	const long id = pick->GetSelection();
	if (id < 0)
	{
		return;
	}
	if (HasItem(static_cast<int>(id)))
	{
		wxMessageBox("This room already has a custom item script for that item.", "Add Custom Item",
			wxOK | wxICON_INFORMATION, this);
		return;
	}
	FinishEntry(true);
	Item item{};
	item.actions.assign(3, Landstalker::ScriptTable::Action(uint16_t(0)));
	item.item = static_cast<uint8_t>(id);
	item.shop = static_cast<uint16_t>(m_room);
	sd->GetItemTable()->push_back(item);
	Rebuild(static_cast<int>(m_entries.size())); // clamps to the new (last) row
}

void RoomShopDialog::OnRemove()
{
	const int row = m_list->GetSelection();
	if (row == wxNOT_FOUND || row >= static_cast<int>(m_entries.size()))
	{
		return;
	}
	if (wxMessageBox("Remove the selected entry? This cannot be undone.", "Remove Entry",
		wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES)
	{
		return;
	}
	const Entry e = m_entries[static_cast<std::size_t>(row)];
	if (!m_can_edit_scripts || !Valid(e)) return;
	FinishEntry(true);
	auto sd = m_gd->GetScriptData();
	if (e.category == ScriptTableTreeCategory::SHOP)
	{
		sd->GetShopTable()->erase(sd->GetShopTable()->begin() + e.index);
	}
	else
	{
		sd->GetItemTable()->erase(sd->GetItemTable()->begin() + e.index);
	}
	Rebuild(std::max(0, row - 1));
}

void RoomShopDialog::SaveFields()
{
	if (!m_can_edit_scripts || !m_current || !Valid(*m_current)) return;
	auto sd = m_gd->GetScriptData();
	if (m_current->category == ScriptTableTreeCategory::SHOP)
	{
		auto& shop = sd->GetShopTable()->at(m_current->index);
		shop.markup = PercentToMarkup(m_markup->GetValue());
		shop.lifestock_markup = PercentToMarkup(m_lifestock_markup->GetValue());
	}
	else
	{
		auto& item = sd->GetItemTable()->at(m_current->index);
		const bool on = m_extra_check->GetValue();
		m_extra_data->Enable(on);
		item.other = on ? std::optional<uint16_t>(m_extra_data->GetValue()) : std::nullopt;
	}
}

void RoomShopDialog::FinishEntry(bool detach)
{
	if (!m_current) return;
	if (m_can_edit_scripts) m_tree->CommitTreeEditing();
	SaveFields();
	m_current.reset();
	if (detach && m_can_edit_scripts)
	{
		// Resizing a script table invalidates pointers held by the tree.
		m_tree->ClearGameData();
		m_tree->SetGameData(m_gd);
	}
}

void RoomShopDialog::EndModal(int result)
{
	for (auto* control : {m_sale_flag, m_map_string, m_save_string})
		if (control) control->CommitPendingSelection();
	FinishEntry(false);
	wxDialog::EndModal(result);
}
