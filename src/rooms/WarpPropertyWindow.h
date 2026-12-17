#ifndef _WARP_PROPERTY_WINDOW_H_
#define _WARP_PROPERTY_WINDOW_H_

#include <wx/dialog.h>
#include <wx/iconbndl.h>
#include <wx/artprov.h>
#include <misc/LookupChoiceControl.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/choice.h>
#include <wx/combobox.h>
#include <wx/arrstr.h>
#include <wx/statline.h>
#include <wx/spinctrl.h>
#include <wx/textctrl.h>
#include <wx/checkbox.h>
#include <wx/button.h>
#include <landstalker/main/GameData.h>
#include <landstalker/rooms/WarpList.h>

class WarpPropertyWindow : public wxDialog
{
public:
    WarpPropertyWindow(wxWindow* parent, uint16_t src_room, int id, Landstalker::WarpList::Warp* warp, Landstalker::GameData& gd);

    virtual ~WarpPropertyWindow();

private:

    void OnClickOK(wxCommandEvent& e);
    void OnClickCancel(wxCommandEvent& e);
    void OnDestinationChanged(wxCommandEvent& e);
    void OnRoom1Toggled(wxCommandEvent& e);

    // The room the destination control names (0xFFFF for <UNKNOWN>).
    uint16_t GetSelectedDestinationRoom() const;
    // A warp within this room is always forward, so the room 1 checkbox is then checked and
    // disabled; otherwise it shows the user's choice.
    void UpdateRoom1Control();

    Landstalker::WarpList::Warp* m_warp;
    int m_id;
    bool m_unknown_selectable;
    uint16_t m_room_src;
    bool m_room1_choice;

    wxStaticText* m_ctrl_dialog_header;
    LookupChoiceControl* m_ctrl_src_room;
    wxSpinCtrl* m_ctrl_src_x;
    wxSpinCtrl* m_ctrl_src_y;
    LookupChoiceControl* m_ctrl_dst_room;
    wxSpinCtrl* m_ctrl_dst_x;
    wxSpinCtrl* m_ctrl_dst_y;
    wxChoice* m_ctrl_type;
    wxChoice* m_ctrl_size;
    wxCheckBox* m_ctrl_room1;
    wxStdDialogButtonSizer* m_sizer_btn;
    wxButton* m_btn_ok;
    wxButton* m_btn_cancel;
};

#endif // _WARP_PROPERTY_WINDOW_H_