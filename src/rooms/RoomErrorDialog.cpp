#include <rooms/RoomErrorDialog.h>

RoomErrorDialog::RoomErrorDialog(wxWindow* parent, const std::vector<std::string>& errors)
    : wxDialog(parent, wxID_ANY, "Room Errors", wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER)
{
    auto* sizer = new wxBoxSizer(wxVERTICAL);
    wxArrayString messages;
    for (const auto& error : errors) messages.Add(wxString::FromUTF8(error));
    if (messages.empty()) messages.Add("No Errors");
    auto* list = new wxListBox(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, messages, wxLB_HSCROLL);
    sizer->Add(list, 1, wxALL | wxEXPAND, 5);
    sizer->Add(CreateStdDialogButtonSizer(wxOK), 0, wxALL | wxALIGN_RIGHT, 5);
    SetSizer(sizer);
    SetMinClientSize(FromDIP(wxSize(300, 200)));
    SetClientSize(FromDIP(wxSize(640, 480)));
    CentreOnParent();
}
