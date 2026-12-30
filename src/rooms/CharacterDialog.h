#ifndef _CHARACTER_DIALOG_H_
#define _CHARACTER_DIALOG_H_

#include <memory>
#include <wx/wx.h>
#include <wx/dataview.h>
#include <rooms/FlagDataViewModel.h>
#include <main/ImageList.h>
#include <landstalker/main/GameData.h>

class CharacterDialog : public wxDialog
{
public:
	CharacterDialog(wxWindow* parent, ImageList* imglst, uint16_t room, std::shared_ptr<Landstalker::GameData> gd);
private:
	bool TransferDataFromWindow() override;
	void UpdateUI();
	void AddRow();
	void DeleteRow();
	wxDataViewCtrl* m_ctrl_list;
	RoomDialogueFlagViewModel* m_model;
	wxBitmapButton* m_add;
	wxBitmapButton* m_delete;
};

#endif // _CHARACTER_DIALOG_H_
