#ifndef _WARP_PROPERTY_WINDOW_H_
#define _WARP_PROPERTY_WINDOW_H_

#include <wx/dialog.h>
#include <landstalker/rooms/WarpList.h>

namespace Landstalker { class RoomData; }
class LookupChoiceControl;
class wxCheckBox;
class wxChoice;
class wxSpinCtrl;

class WarpPropertyWindow : public wxDialog
{
public:
    using Warp = Landstalker::WarpList::Warp;
    WarpPropertyWindow(wxWindow* parent, uint16_t room, int id, const Warp& warp,
                       const Landstalker::RoomData& data);

    const Warp& GetWarp() const { return m_warp; }

private:
    bool TransferDataFromWindow() override;
    void UpdateRoom1Control();

    Warp m_warp;
    uint16_t m_room_src;
    bool m_room1_choice;
    wxSpinCtrl* m_ctrl_src_x;
    wxSpinCtrl* m_ctrl_src_y;
    LookupChoiceControl* m_ctrl_dst_room;
    wxSpinCtrl* m_ctrl_dst_x;
    wxSpinCtrl* m_ctrl_dst_y;
    wxChoice* m_ctrl_type;
    wxChoice* m_ctrl_size;
    wxCheckBox* m_ctrl_room1;
};

#endif
