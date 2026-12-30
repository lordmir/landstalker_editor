#include <rooms/WarpPropertyWindow.h>
#include <landstalker/main/RoomData.h>
#include <misc/LookupChoiceControl.h>

#include <wx/wx.h>
#include <wx/spinctrl.h>
#include <algorithm>
#include <array>

namespace
{
// The game allows a warp to extend along only one axis.
constexpr std::array<std::pair<uint8_t, uint8_t>, 5> sizes{{
    {1, 1}, {2, 1}, {3, 1}, {1, 2}, {1, 3}
}};
}

WarpPropertyWindow::WarpPropertyWindow(wxWindow* parent, uint16_t room, int id,
                                       const Warp& warp, const Landstalker::RoomData& data)
    : wxDialog(parent, wxID_ANY, wxString::Format("Edit Warp %d", id)),
      m_warp(warp), m_room_src(room), m_room1_choice(warp.room1 == room)
{
    const auto forward = m_room1_choice ? warp : warp.Reversed();
    auto* outer = new wxBoxSizer(wxVERTICAL);
    auto* fields = new wxFlexGridSizer(2, FromDIP(6), FromDIP(8));
    fields->AddGrowableCol(1);
    outer->Add(fields, 0, wxALL | wxEXPAND, FromDIP(10));
    auto add = [&](const wxString& label, wxWindow* field)
    {
        fields->Add(new wxStaticText(this, wxID_ANY, label), 0, wxALIGN_CENTER_VERTICAL);
        fields->Add(field, 1, wxEXPAND);
    };

    wxArrayString rooms;
    for (std::size_t i = 0; i < data.GetRoomCount(); ++i)
    {
        rooms.Add(wxString::Format("[%03d] ", static_cast<int>(i)) + data.GetRoom(i)->GetDisplayName());
    }
    auto* source = new wxStaticText(this, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxST_ELLIPSIZE_END);
    source->SetMinSize(FromDIP(wxSize(310, -1)));
    if (room < rooms.size())
    {
        source->SetLabelText(rooms[room]);
    }
    add("Source room", source);
    m_ctrl_dst_room = new LookupChoiceControl(this, wxID_ANY, wxEmptyString, rooms);
    if (forward.room2 < rooms.size())
    {
        m_ctrl_dst_room->SetSelection(forward.room2);
    }
    add("Destination room", m_ctrl_dst_room);

    m_ctrl_type = new wxChoice(this, wxID_ANY);
    for (auto label : {"[0] Normal", "[1] Stairs SE", "[2] Stairs SW", "[3] Unknown"})
    {
        m_ctrl_type->Append(label);
    }
    if (static_cast<unsigned>(warp.type) < m_ctrl_type->GetCount())
    {
        m_ctrl_type->SetSelection(static_cast<int>(warp.type));
    }
    add("Type", m_ctrl_type);

    m_ctrl_size = new wxChoice(this, wxID_ANY);
    int selected_size = wxNOT_FOUND;
    for (auto [x, y] : sizes)
    {
        const int index = m_ctrl_size->Append(wxString::Format("%d x %d", x, y));
        if (x == warp.x_size && y == warp.y_size)
        {
            selected_size = index;
        }
    }
    m_ctrl_size->SetSelection(selected_size);
    add("Size", m_ctrl_size);

    auto coordinates = [&](const wxString& label, int x, int y, wxSpinCtrl*& ctrl_x, wxSpinCtrl*& ctrl_y)
    {
        fields->Add(new wxStaticText(this, wxID_ANY, label), 0, wxALIGN_CENTER_VERTICAL);
        auto* row = new wxBoxSizer(wxHORIZONTAL);
        fields->Add(row, 1, wxEXPAND);
        auto spin = [&](const wxString& axis, int value)
        {
            row->Add(new wxStaticText(this, wxID_ANY, axis), 0, wxALIGN_CENTER_VERTICAL | wxLEFT | wxRIGHT, FromDIP(5));
            // Keep existing coordinates outside the usual grid intact when editing other fields.
            auto* field = new wxSpinCtrl(this, wxID_ANY, "", wxDefaultPosition, wxDefaultSize,
                                         wxSP_ARROW_KEYS, 0, std::max(63, value), value);
            row->Add(field, 1);
            return field;
        };
        ctrl_x = spin("X", x);
        ctrl_y = spin("Y", y);
    };
    coordinates("Source", forward.x1, forward.y1, m_ctrl_src_x, m_ctrl_src_y);
    coordinates("Destination", forward.x2, forward.y2, m_ctrl_dst_x, m_ctrl_dst_y);

    m_ctrl_room1 = new wxCheckBox(this, wxID_ANY, "This room is first (room 1)");
    m_ctrl_room1->SetToolTip("For stairs, arrival from room 1 moves one cell back along Y (SE) or X (SW). "
        "Arrival from room 2 moves one cell forward. For normal warps this only sets table order.");
    outer->Add(m_ctrl_room1, 0, wxLEFT | wxRIGHT, FromDIP(10));
    UpdateRoom1Control();
    m_ctrl_dst_room->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { UpdateRoom1Control(); });
    m_ctrl_room1->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { m_room1_choice = m_ctrl_room1->GetValue(); });
    outer->Add(CreateSeparatedButtonSizer(wxOK | wxCANCEL), 0, wxALL | wxEXPAND, FromDIP(10));
    SetSizerAndFit(outer);
    CentreOnParent();
}

void WarpPropertyWindow::UpdateRoom1Control()
{
    const bool same_room = m_ctrl_dst_room->GetSelection() == m_room_src;
    m_ctrl_room1->SetValue(same_room || m_room1_choice);
    m_ctrl_room1->Enable(!same_room);
}

bool WarpPropertyWindow::TransferDataFromWindow()
{
    m_ctrl_dst_room->CommitPendingSelection();
    const int destination = m_ctrl_dst_room->GetSelection();
    const int size = m_ctrl_size->GetSelection();
    if (destination < 0 || static_cast<unsigned>(destination) >= m_ctrl_dst_room->GetCount() ||
        m_room_src >= m_ctrl_dst_room->GetCount() || size < 0 || static_cast<std::size_t>(size) >= sizes.size() ||
        m_ctrl_type->GetSelection() == wxNOT_FOUND)
    {
        wxMessageBox("Select a valid room, type and size.", "Edit Warp", wxOK | wxICON_ERROR, this);
        return false;
    }
    m_warp.type = static_cast<Warp::Type>(m_ctrl_type->GetSelection());
    m_warp.x_size = sizes[size].first;
    m_warp.y_size = sizes[size].second;
    m_warp.room1 = m_room_src;
    m_warp.x1 = m_ctrl_src_x->GetValue();
    m_warp.y1 = m_ctrl_src_y->GetValue();
    m_warp.room2 = static_cast<uint16_t>(destination);
    m_warp.x2 = m_ctrl_dst_x->GetValue();
    m_warp.y2 = m_ctrl_dst_y->GetValue();
    if (destination != m_room_src && !m_ctrl_room1->GetValue())
    {
        m_warp = m_warp.Reversed();
    }
    return true;
}
