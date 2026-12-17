#include <rooms/WarpPropertyWindow.h>

#include <wx/settings.h>
#include <wx/wrapsizer.h>
#include <landstalker/misc/Utils.h>
#include <cmath>
#include <algorithm>
#include <vector>

namespace
{
int ComboSelectionOrParsed(const LookupChoiceControl* combo, int fallback)
{
    const int sel = combo->GetSelection();
    if (sel != wxNOT_FOUND)
    {
        return sel;
    }
    return fallback;
}
}

enum ID
{
    ID_HEADER = 20001,
    ID_SRC_ROOM,
    ID_SRC_X,
    ID_SRC_Y,
    ID_DST_ROOM,
    ID_DST_X,
    ID_DST_Y,
    ID_TYPE,
    ID_SIZE,
    ID_ROOM1
};

#if defined(__WXMSW__)
#define DLG_SIZE wxSize(500, 280)
#else
#define DLG_SIZE wxSize(500, 385)
#endif

WarpPropertyWindow::WarpPropertyWindow(wxWindow* parent, uint16_t src_room, int id, Landstalker::WarpList::Warp* warp, Landstalker::GameData& gd)
    : wxDialog(parent, wxID_ANY, "Edit Warp", wxDefaultPosition, DLG_SIZE),
      m_warp(warp),
      m_id(id),
      m_unknown_selectable(false),
      m_room_src(src_room)
{
    wxBoxSizer* szr1 = new wxBoxSizer(wxVERTICAL);
    this->SetSizer(szr1);

    m_ctrl_dialog_header = new wxStaticText(this, ID_HEADER, Landstalker::StrPrintf("Edit Warp %d", id), wxDefaultPosition, wxDLG_UNIT(this, wxSize(-1, -1)), 0);
    wxFont m_ctrl_dialog_header_font = wxSystemSettings::GetFont(wxSYS_DEFAULT_GUI_FONT);
    m_ctrl_dialog_header_font.SetWeight(wxFONTWEIGHT_BOLD);
    m_ctrl_dialog_header->SetFont(m_ctrl_dialog_header_font);
    szr1->Add(m_ctrl_dialog_header, 0, wxALL, 5);

    wxFlexGridSizer* szr2a = new wxFlexGridSizer(2, 2, 0, 0);
    szr2a->SetFlexibleDirection(wxBOTH);
    szr2a->SetNonFlexibleGrowMode(wxFLEX_GROWMODE_SPECIFIED);
    szr2a->AddGrowableCol(1, 1);

    szr1->Add(szr2a, 0, wxEXPAND, 0);
    szr2a->Add(new wxStaticText(this, wxID_ANY, "Source Room:"), 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    wxArrayString room_names;
    for (std::size_t i = 0; i < gd.GetRoomData()->GetRoomCount(); ++i)
    {
        room_names.Add(Landstalker::StrWPrintf("[%03d] %ls", i, gd.GetRoomData()->GetRoom(i)->GetDisplayName().c_str()));
    }
    m_ctrl_src_room = new LookupChoiceControl(this, ID_SRC_ROOM, room_names[src_room], room_names,
        wxDefaultPosition, wxDLG_UNIT(this, wxSize(-1, -1)));
    m_ctrl_src_room->SetSelection(src_room);
    m_ctrl_src_room->Enable(false);
    szr2a->Add(m_ctrl_src_room, 1, wxALL | wxEXPAND | wxALIGN_CENTER_VERTICAL, 5);

    szr2a->Add(new wxStaticText(this, wxID_ANY, "Destination Room:"), 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    if (warp->room1 == src_room ? warp->room2 == 0xFFFF : warp->room1 == 0xFFFF)
    {
        room_names.insert(room_names.begin(), "<UNKNOWN>");
        m_unknown_selectable = true;
    }
    m_ctrl_dst_room = new LookupChoiceControl(this, ID_DST_ROOM, wxEmptyString, room_names,
        wxDefaultPosition, wxDLG_UNIT(this, wxSize(-1, -1)));
        if (m_unknown_selectable)
        {
            if (warp->room1 == src_room ? warp->room2 == 0xFFFF : warp->room1 == 0xFFFF)
        {
            m_ctrl_dst_room->SetSelection(0);
        }
        else
        {
            m_ctrl_dst_room->SetSelection((warp->room1 == src_room ? warp->room2 : warp->room1) + 1);
        }
    }
    else
    {
        m_ctrl_dst_room->SetSelection(warp->room1 == src_room ? warp->room2 : warp->room1);
    }
    szr2a->Add(m_ctrl_dst_room, 1, wxALL | wxEXPAND | wxALIGN_CENTER_VERTICAL, 5);
    
    
    wxBoxSizer* szr2c = new wxBoxSizer(wxHORIZONTAL);
    szr1->Add(szr2c, 0, wxEXPAND, 0);
    
    wxArrayString type_names;
    type_names.Add("[0] Normal");
    type_names.Add("[1] Stairs SE");
    type_names.Add("[2] Stairs SW");
    type_names.Add("[3] Unknown");
    wxArrayString size_names;
    size_names.Add("1X1");
    size_names.Add("2X1");
    size_names.Add("3X1");
    size_names.Add("1X2");
    size_names.Add("1X3");
    
    szr2c->Add(new wxStaticText(this, wxID_ANY, "Type:"), 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    m_ctrl_type = new wxChoice(this, ID_TYPE, wxDefaultPosition, wxDLG_UNIT(this, wxSize(-1, -1)), type_names, 0);
    m_ctrl_type->SetSelection(static_cast<int>(warp->type));
    szr2c->Add(m_ctrl_type, 1, wxALL | wxEXPAND, 5);
    szr2c->Add(new wxStaticText(this, wxID_ANY, "Size:"), 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    m_ctrl_size = new wxChoice(this, ID_SIZE, wxDefaultPosition, wxDLG_UNIT(this, wxSize(-1, -1)), size_names, 0);
    m_ctrl_size->SetSelection(warp->y_size > 1 ? warp->y_size + 1 : warp->x_size - 1);
    szr2c->Add(m_ctrl_size, 1, wxALL | wxEXPAND, 5);

    // Which of the two rooms is room 1 in the ROM's warp table. The source and destination
    // fields stay "this room" and "the other room" either way; this only decides their order.
    m_ctrl_room1 = new wxCheckBox(this, ID_ROOM1, "This room is first (room 1)");
    m_room1_choice = warp->room1 == src_room;
    m_ctrl_room1->SetToolTip("Checked: this room is room 1 of the warp in the ROM's warp table, and "
        "the destination room is room 2. Unchecked: the destination room is room 1.\n"
        "For a normal warp this is only the table order. For stairs it decides which way the "
        "arrival cell moves. The player never arrives on the other room's stairs cell but one "
        "cell past it: -1 along the stairs (Y for Stairs SE, X for Stairs SW) when going from "
        "room 1, +1 when going from room 2.\n"
        "A warp within this room always has this room first.");
    szr1->Add(m_ctrl_room1, 0, wxALL, 5);
    UpdateRoom1Control();
    
    wxWrapSizer* szr3 = new wxWrapSizer(wxHORIZONTAL);
    szr1->Add(szr3, 0, wxEXPAND, 0);
    wxBoxSizer* szr3a = new wxBoxSizer(wxVERTICAL);
    szr3->Add(szr3a, 0, wxEXPAND, 0);
    wxBoxSizer* szr3ai = new wxBoxSizer(wxHORIZONTAL);
    szr3a->Add(szr3ai, 1, wxEXPAND, 0);
    szr3ai->Add(new wxStaticText(this, wxID_ANY, "Source X:"), 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    m_ctrl_src_x = new wxSpinCtrl(this, ID_SRC_X, wxT("0"), wxDefaultPosition, wxDLG_UNIT(this, wxSize(-1, -1)), wxSP_ARROW_KEYS);
    m_ctrl_src_x->SetRange(0, 63);
    m_ctrl_src_x->SetValue(warp->room1 == src_room ? warp->x1 : warp->x2);
    m_ctrl_src_x->SetIncrement(1);
    szr3ai->Add(m_ctrl_src_x, 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    szr3ai->Add(new wxStaticText(this, wxID_ANY, "Y:"), 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    m_ctrl_src_y = new wxSpinCtrl(this, ID_SRC_Y, wxT("0"), wxDefaultPosition, wxDLG_UNIT(this, wxSize(-1, -1)), wxSP_ARROW_KEYS);
    m_ctrl_src_y->SetRange(0, 63);
    m_ctrl_src_y->SetValue(warp->room1 == src_room ? warp->y1 : warp->y2);
    m_ctrl_src_y->SetIncrement(1);
    szr3ai->Add(m_ctrl_src_y, 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    wxBoxSizer* szr3b = new wxBoxSizer(wxVERTICAL);
    szr3->Add(szr3b, 0, wxEXPAND, 0);
    wxBoxSizer* szr3bi = new wxBoxSizer(wxHORIZONTAL);
    szr3b->Add(szr3bi, 1, wxEXPAND, 0);
    szr3bi->Add(new wxStaticText(this, wxID_ANY, "Destination X:"), 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    m_ctrl_dst_x = new wxSpinCtrl(this, ID_DST_X, wxT("0"), wxDefaultPosition, wxDLG_UNIT(this, wxSize(-1, -1)), wxSP_ARROW_KEYS);
    m_ctrl_dst_x->SetRange(0, 63);
    m_ctrl_dst_x->SetValue(warp->room1 == src_room ? warp->x2 : warp->x1);
    m_ctrl_dst_x->SetIncrement(1);
    szr3bi->Add(m_ctrl_dst_x, 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    szr3bi->Add(new wxStaticText(this, wxID_ANY, "Y:"), 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    m_ctrl_dst_y = new wxSpinCtrl(this, ID_DST_Y, wxT("0"), wxDefaultPosition, wxDLG_UNIT(this, wxSize(-1, -1)), wxSP_ARROW_KEYS);
    m_ctrl_dst_y->SetRange(0, 63);
    m_ctrl_dst_y->SetValue(warp->room1 == src_room ? warp->y2 : warp->y1);
    m_ctrl_dst_y->SetIncrement(1);
    szr3bi->Add(m_ctrl_dst_y, 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);

    wxBoxSizer* szr2d = new wxBoxSizer(wxHORIZONTAL);
    szr1->Add(szr2d, 1, wxEXPAND, 0);
    m_sizer_btn = new wxStdDialogButtonSizer();
    szr1->Add(m_sizer_btn, 0, wxALL | wxEXPAND, 5);
    m_btn_ok = new wxButton(this, wxID_OK, wxT(""), wxDefaultPosition, wxDLG_UNIT(this, wxSize(-1, -1)), 0);
    m_btn_ok->SetDefault();
    m_sizer_btn->AddButton(m_btn_ok);
    m_btn_cancel = new wxButton(this, wxID_CANCEL, wxT(""), wxDefaultPosition, wxDLG_UNIT(this, wxSize(-1, -1)), 0);
    m_sizer_btn->AddButton(m_btn_cancel);
    m_sizer_btn->Realize();

    CentreOnParent(wxBOTH);
    SetAffirmativeId(wxID_OK);
    SetEscapeId(wxID_CANCEL);

    m_btn_ok->Connect(wxEVT_COMMAND_BUTTON_CLICKED, wxCommandEventHandler(WarpPropertyWindow::OnClickOK), NULL, this);
    m_btn_cancel->Connect(wxEVT_COMMAND_BUTTON_CLICKED, wxCommandEventHandler(WarpPropertyWindow::OnClickCancel), NULL, this);
    m_ctrl_dst_room->Bind(wxEVT_CHOICE, &WarpPropertyWindow::OnDestinationChanged, this);
    m_ctrl_room1->Bind(wxEVT_CHECKBOX, &WarpPropertyWindow::OnRoom1Toggled, this);
}

WarpPropertyWindow::~WarpPropertyWindow()
{
    m_btn_ok->Disconnect(wxEVT_COMMAND_BUTTON_CLICKED, wxCommandEventHandler(WarpPropertyWindow::OnClickOK), NULL, this);
    m_btn_cancel->Disconnect(wxEVT_COMMAND_BUTTON_CLICKED, wxCommandEventHandler(WarpPropertyWindow::OnClickCancel), NULL, this);
    m_ctrl_dst_room->Unbind(wxEVT_CHOICE, &WarpPropertyWindow::OnDestinationChanged, this);
    m_ctrl_room1->Unbind(wxEVT_CHECKBOX, &WarpPropertyWindow::OnRoom1Toggled, this);
}

uint16_t WarpPropertyWindow::GetSelectedDestinationRoom() const
{
    const uint16_t current_dst_room = (m_warp->room1 == m_room_src) ? m_warp->room2 : m_warp->room1;
    const int fallback_dst_selection = m_unknown_selectable ?
        (current_dst_room == 0xFFFF ? 0 : static_cast<int>(current_dst_room) + 1) :
        static_cast<int>(current_dst_room);
    const int dst_selection = ComboSelectionOrParsed(m_ctrl_dst_room, fallback_dst_selection);
    if (m_unknown_selectable)
    {
        return dst_selection == 0 ? 0xFFFF : static_cast<uint16_t>(dst_selection - 1);
    }
    return static_cast<uint16_t>(dst_selection);
}

void WarpPropertyWindow::UpdateRoom1Control()
{
    if (GetSelectedDestinationRoom() == m_room_src)
    {
        m_ctrl_room1->SetValue(true);
        m_ctrl_room1->Enable(false);
    }
    else
    {
        m_ctrl_room1->SetValue(m_room1_choice);
        m_ctrl_room1->Enable(true);
    }
}

void WarpPropertyWindow::OnDestinationChanged(wxCommandEvent& evt)
{
    UpdateRoom1Control();
    evt.Skip();
}

void WarpPropertyWindow::OnRoom1Toggled(wxCommandEvent& evt)
{
    m_room1_choice = m_ctrl_room1->GetValue();
    evt.Skip();
}

void WarpPropertyWindow::OnClickOK(wxCommandEvent& /*evt*/)
{
    m_ctrl_dst_room->CommitPendingSelection();

    m_warp->type = static_cast<Landstalker::WarpList::Warp::Type>(m_ctrl_type->GetSelection());
    if (m_ctrl_size->GetSelection() > 2)
    {
        m_warp->x_size = 1;
        m_warp->y_size = m_ctrl_size->GetSelection() - 1;
    }
    else
    {
        m_warp->x_size = m_ctrl_size->GetSelection() + 1;
        m_warp->y_size = 1;
    }

    const uint16_t dst_room = GetSelectedDestinationRoom();

    // Both ends are written in full, so toggling the checkbox swaps room1/room2 and their
    // coordinates: this room and its cell go to whichever side the checkbox chose. A warp
    // within this room is always forward: the game only reads room 1's cell, so swapping
    // would turn it into the opposite one-way warp.
    const bool this_room_first = dst_room == m_room_src || m_ctrl_room1->GetValue();
    if (this_room_first)
    {
        m_warp->room1 = m_room_src;
        m_warp->x1 = m_ctrl_src_x->GetValue();
        m_warp->y1 = m_ctrl_src_y->GetValue();
        m_warp->room2 = dst_room;
        m_warp->x2 = m_ctrl_dst_x->GetValue();
        m_warp->y2 = m_ctrl_dst_y->GetValue();
    }
    else
    {
        m_warp->room2 = m_room_src;
        m_warp->x2 = m_ctrl_src_x->GetValue();
        m_warp->y2 = m_ctrl_src_y->GetValue();
        m_warp->room1 = dst_room;
        m_warp->x1 = m_ctrl_dst_x->GetValue();
        m_warp->y1 = m_ctrl_dst_y->GetValue();
    }

    EndModal(wxID_OK);
}

void WarpPropertyWindow::OnClickCancel(wxCommandEvent& /*evt*/)
{
    EndModal(wxID_CANCEL);
}
