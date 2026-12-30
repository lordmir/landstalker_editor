#include <misc/SelectionControlFrame.h>
#include <algorithm>
#include <wx/wupdlock.h>

SelectionControlFrame::SelectionControlFrame(wxWindow* parent, ImageList* imglst, bool immediate)
    : wxWindow(parent, wxID_ANY, wxDefaultPosition, { 220, 200 }, wxTAB_TRAVERSAL),
    m_target(parent), m_immediate(immediate)
{
    const int plus_img = imglst->GetIdx("plus");
    const int minus_img = imglst->GetIdx("minus");
    const int up_img = imglst->GetIdx("up");
    const int down_img = imglst->GetIdx("down");
    wxBoxSizer* vboxsizer = new wxBoxSizer(wxVERTICAL);
    this->SetSizer(vboxsizer);

    m_buttons_boxsizer = new wxBoxSizer(wxHORIZONTAL);

    vboxsizer->Add(m_buttons_boxsizer, 0, 0);
    m_ctrl_add = new wxBitmapButton(this, wxID_ADD, imglst->GetBitmap(plus_img), wxDefaultPosition, wxDLG_UNIT(this, wxSize(-1, -1)), wxBU_AUTODRAW);
    m_buttons_boxsizer->Add(m_ctrl_add, 0, 0, 0);
    m_ctrl_delete = new wxBitmapButton(this, wxID_DELETE, imglst->GetBitmap(minus_img), wxDefaultPosition, wxDLG_UNIT(this, wxSize(-1, -1)), wxBU_AUTODRAW);
    m_buttons_boxsizer->Add(m_ctrl_delete, 0, 0, 0);
    m_ctrl_move_up = new wxBitmapButton(this, wxID_UP, imglst->GetBitmap(up_img), wxDefaultPosition, wxDLG_UNIT(this, wxSize(-1, -1)), wxBU_AUTODRAW);
    m_buttons_boxsizer->Add(m_ctrl_move_up, 0, 0, 0);
    m_ctrl_move_down = new wxBitmapButton(this, wxID_DOWN, imglst->GetBitmap(down_img), wxDefaultPosition, wxDLG_UNIT(this, wxSize(-1, -1)), wxBU_AUTODRAW);
    m_buttons_boxsizer->Add(m_ctrl_move_down, 0, 0, 0);

    m_ctrl_list = new wxListBox(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxArrayString(), wxWANTS_CHARS);
    vboxsizer->Add(m_ctrl_list, 1, wxALL | wxEXPAND);

    m_ctrl_list->Bind(wxEVT_LISTBOX, &SelectionControlFrame::OnSelect, this);
    m_ctrl_list->Bind(wxEVT_LISTBOX_DCLICK, &SelectionControlFrame::OnListDoubleClick, this);
    m_ctrl_list->Bind(wxEVT_KEY_DOWN, &SelectionControlFrame::OnKeyDown, this);
    m_ctrl_add->Bind(wxEVT_BUTTON, &SelectionControlFrame::OnAdd, this);
    m_ctrl_delete->Bind(wxEVT_BUTTON, &SelectionControlFrame::OnDelete, this);
    m_ctrl_move_up->Bind(wxEVT_BUTTON, &SelectionControlFrame::OnMoveUp, this);
    m_ctrl_move_down->Bind(wxEVT_BUTTON, &SelectionControlFrame::OnMoveDown, this);
    for (auto* button : {m_ctrl_add, m_ctrl_delete, m_ctrl_move_up, m_ctrl_move_down})
        button->Bind(wxEVT_KEY_DOWN, &SelectionControlFrame::OnKeyDown, this);
    m_ctrl_add->SetToolTip("Add");
    m_ctrl_delete->SetToolTip("Delete");
    m_ctrl_move_up->SetToolTip("Move up");
    m_ctrl_move_down->SetToolTip("Move down");
    UpdateButtons();
}

void SelectionControlFrame::UseCompactButtons()
{
    const auto size = FromDIP(wxSize(24, 24));
    for (auto* item : m_buttons_boxsizer->GetChildren())
    {
        if (auto* button = item->GetWindow())
        {
            button->SetMinSize(size);
            button->SetMaxSize(size);
        }
    }
    Layout();
}

void SelectionControlFrame::UpdateButtons()
{
    const int row = m_ctrl_list->GetSelection();
    m_ctrl_delete->Enable(row >= 0);
    const int movable = MovableCount();
    m_ctrl_move_up->Enable(row > 0 && row < movable);
    m_ctrl_move_down->Enable(row >= 0 && row + 1 < movable);
}

void SelectionControlFrame::SetSelected(int selected)
{
    const int row = selected > 0 && selected <= static_cast<int>(m_ctrl_list->GetCount())
        ? selected - 1 : wxNOT_FOUND;
    if (m_ctrl_list->GetSelection() != row) m_ctrl_list->SetSelection(row);
    UpdateButtons();
}

int SelectionControlFrame::GetSelected()
{
    auto sel = m_ctrl_list->GetSelection() + 1;
    if (sel > 0 && sel <= GetMaxSelection())
    {
        return sel;
    }
    return -1;
}

void SelectionControlFrame::FireEvent(const wxEventType& e)
{
    wxCommandEvent evt(e);
    evt.SetEventObject(this);
    evt.SetClientData(m_target);
    evt.SetInt(GetSelected());
    evt.SetString(m_ctrl_list->GetStringSelection());
    // A floating AUI pane can have a different native parent. Room commands
    // must also run before a later room or selection change can retarget them.
    if (m_immediate) m_target->GetEventHandler()->ProcessEvent(evt);
    else wxPostEvent(m_target, evt);
}

void SelectionControlFrame::UpdateUI()
{
    const int selected = m_ctrl_list->GetSelection();
    const unsigned count = std::max(0, GetMaxSelection());
    std::vector<wxString> labels;
    labels.reserve(count);
    bool changed = count != m_ctrl_list->GetCount();
    for (unsigned i = 0; i < count; ++i)
    {
        labels.emplace_back(MakeLabel(i));
        if (!changed && m_ctrl_list->GetString(i) != labels.back()) changed = true;
    }
    if (changed)
    {
        wxWindowUpdateLocker lock(m_ctrl_list);
        while (m_ctrl_list->GetCount() > count)
            m_ctrl_list->Delete(m_ctrl_list->GetCount() - 1);
        for (unsigned i = 0; i < count; ++i)
        {
            if (i >= m_ctrl_list->GetCount()) m_ctrl_list->Append(labels[i]);
            else if (m_ctrl_list->GetString(i) != labels[i]) m_ctrl_list->SetString(i, labels[i]);
        }
        SetSelected(selected + 1);
    }
    UpdateOtherControls();
}

void SelectionControlFrame::OnSelect(wxCommandEvent& /*evt*/)
{
    UpdateButtons();
    Select();
}

void SelectionControlFrame::OnListDoubleClick(wxCommandEvent& /*evt*/)
{
    if (GetSelected() > 0) OpenElement();
}

void SelectionControlFrame::OnKeyDown(wxKeyEvent& evt)
{
    if (m_immediate && evt.GetEventObject() == m_ctrl_list &&
        (evt.GetKeyCode() == WXK_RETURN || evt.GetKeyCode() == WXK_NUMPAD_ENTER) && GetSelected() > 0)
    {
        OpenElement();
    }
    else if (evt.GetKeyCode() != WXK_RETURN)
    {
        // Skip only what we did not act on, so the list still gets its own navigation
        // keys and a key we did handle is not applied twice.
        evt.Skip(!HandleKeyPress(evt.GetKeyCode(), evt.GetModifiers()));
    }
    else
    {
        evt.Skip();
    }
}

void SelectionControlFrame::OnAdd(wxCommandEvent& /*evt*/)
{
    Add();
}

void SelectionControlFrame::OnDelete(wxCommandEvent& /*evt*/)
{
    if (GetSelected() > 0) Delete();
}

void SelectionControlFrame::OnMoveUp(wxCommandEvent& /*evt*/)
{
    if (GetSelected() > 1 && GetSelected() <= MovableCount()) MoveUp();
}

void SelectionControlFrame::OnMoveDown(wxCommandEvent& /*evt*/)
{
    if (GetSelected() > 0 && GetSelected() < MovableCount()) MoveDown();
}
