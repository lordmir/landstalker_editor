#ifndef _SOUND_EVENT_LIST_COLUMN_H_
#define _SOUND_EVENT_LIST_COLUMN_H_

#include <functional>

#include <wx/string.h>

#include <audio/SoundEventFormat.h>
#include <landstalker/main/MusicData.h>

class wxWindow;
class wxSizer;
class wxStaticBoxSizer;
class wxListEvent;
class wxButton;
class wxContextMenuEvent;
class wxMenu;

// One channel's event list, as a self-contained UI unit: a titled box containing a small
// add/delete/move-up/move-down toolbar and a list control (one row per event), plus a right-click
// context menu with the same actions. Reads/writes the channel's events through a pair of
// callbacks rather than owning the data itself, so the same component works for both
// music and full or overlay sound effects.
//
// Used by AudioSequenceEditorFrame, which also handles the keyboard shortcuts (digits to
// switch focus, Del/Enter/Shift+arrows, and the letter keys to insert a given event kind) and
// forward them to whichever column currently has focus via HasListFocus()/InsertDefault() etc.
class SoundEventListColumn
{
public:
    using EventStream = Landstalker::MusicData::EventStream;
    using GetEventsFn = std::function<EventStream()>;
    using SetEventsFn = std::function<bool(const EventStream&)>;

    SoundEventListColumn(wxWindow* parent, const wxString& label, SoundEventChannelKind kind,
        GetEventsFn get_events, SetEventsFn set_events);

    wxSizer* GetSizer() const;
    // The static box itself - needed to Show()/Hide() and relabel the whole column (AudioSequenceEditorFrame
    // shows only as many columns as the current SFX type has channels).
    wxWindow* GetBoxWindow() const;

    void SetLabel(const wxString& label);
    void SetChannelKind(SoundEventChannelKind kind);
    // Repopulates the list from GetEventsFn() - call after Set*() elsewhere changes this channel's
    // data (e.g. the owning frame loading a different pool entry).
    void Refresh();
    void SetPlayback(bool active, long row);

    bool HasListFocus() const;
    void SetFocus();

    void InsertDefault(SoundEventInsertKind kind);
    void DeleteSelected();
    void EditSelected();
    void MoveSelected(int direction); // -1 up, +1 down

private:
    void BuildInsertMenu(wxMenu& menu, std::vector<SoundEventInsertKind>& kinds_out) const;
    void ShowInsertMenu();
    void ApplyEdit(EventStream events, long first, long last, long selection);
    void SelectRow(long row);
    bool CanMove(long row, int direction) const;
    void UpdateButtons();

    void OnItemActivated(wxListEvent& evt);
    void OnContextMenu(wxContextMenuEvent& evt);

    wxStaticBoxSizer* m_box = nullptr;
    class EventList;
    EventList* m_list = nullptr;
    wxButton* m_add_btn = nullptr;
    wxButton* m_del_btn = nullptr;
    wxButton* m_up_btn = nullptr;
    wxButton* m_down_btn = nullptr;

    std::size_t m_revision = 0;
    bool m_playing = false;
    SoundEventChannelKind m_kind;
    GetEventsFn m_get;
    SetEventsFn m_set;
};

#endif // _SOUND_EVENT_LIST_COLUMN_H_
