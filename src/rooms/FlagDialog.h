#ifndef _FLAG_DIALOG_H_
#define _FLAG_DIALOG_H_

#include <cstdint>
#include <memory>
#include <wx/wx.h>
#include <wx/dataview.h>
#include <wx/listbook.h>
#include <map>
#include <landstalker/main/GameData.h>
#include <landstalker/rooms/Flags.h>
#include <main/ImageList.h>
#include <rooms/FlagDataViewModel.h>

class FlagDialog : public wxDialog
{
public:
	FlagDialog(wxWindow* parent, ImageList* imglst, uint16_t room, std::shared_ptr<Landstalker::GameData> gd);
	bool HasChanges() const;

private:
	bool TransferDataFromWindow() override;
	void AddPage(Landstalker::FlagType type, const std::string& name, RoomFlagListModel* model);
	void UpdateUI();
	void ChangeRows(int action);
	Landstalker::FlagType GetSelectedTab() const;

	std::shared_ptr<wxArrayString> m_choices = std::make_shared<wxArrayString>();
	std::vector<Landstalker::FlagType> m_pages;
	std::shared_ptr<Landstalker::GameData> m_gd;
	uint16_t m_roomnum;
	std::map<Landstalker::FlagType, wxDataViewCtrl*> m_dvc_ctrls;
	wxListbook* m_tabs;
	wxBitmapButton* m_ctrl_add;
	wxBitmapButton* m_ctrl_delete;
	wxBitmapButton* m_ctrl_move_up;
	wxBitmapButton* m_ctrl_move_down;
	std::map<Landstalker::FlagType, RoomFlagListModel*> m_models;
};

#endif // _FLAG_DIALOG_H_
