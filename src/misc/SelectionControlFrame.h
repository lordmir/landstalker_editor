#ifndef _SELECTION_CONTROL_FRAME_H_
#define _SELECTION_CONTROL_FRAME_H_

#include <wx/wx.h>
#include <vector>
#include <main/ImageList.h>

class SelectionControlFrame : public wxWindow
{
public:
	SelectionControlFrame(wxWindow* parent, ImageList* imglst, bool immediate = false);

	void SetSelected(int selected);
	int GetSelected();
	virtual int GetMaxSelection() const = 0;
protected:
	virtual void Select() = 0;
	virtual void Add() = 0;
	virtual void Delete() = 0;
	virtual void MoveUp() = 0;
	virtual void MoveDown() = 0;
	virtual void OpenElement() = 0;
	virtual bool HandleKeyPress(unsigned int key, unsigned int modifiers) = 0;
	virtual void UpdateOtherControls() {}
	virtual int MovableCount() const { return static_cast<int>(m_ctrl_list->GetCount()); }
	void FireEvent(const wxEventType& e);
	void UpdateUI();
	void UseCompactButtons();
	virtual std::wstring MakeLabel(int index) const = 0;

	wxBoxSizer* m_buttons_boxsizer;
	wxListBox* m_ctrl_list;
	wxBitmapButton* m_ctrl_add;
	wxBitmapButton* m_ctrl_delete;
	wxBitmapButton* m_ctrl_move_up;
	wxBitmapButton* m_ctrl_move_down;
private:
	wxWindow* m_target;
	bool m_immediate;
	void UpdateButtons();
	void OnSelect(wxCommandEvent& evt);
	void OnListDoubleClick(wxCommandEvent& evt);
	void OnKeyDown(wxKeyEvent& evt);
	void OnAdd(wxCommandEvent& evt);
	void OnDelete(wxCommandEvent& evt);
	void OnMoveUp(wxCommandEvent& evt);
	void OnMoveDown(wxCommandEvent& evt);
};

#endif // _SELECTION_CONTROL_FRAME_H_