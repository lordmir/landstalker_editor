#ifndef _CHEST_DIALOG_H_
#define _CHEST_DIALOG_H_

#include <memory>
#include <wx/wx.h>
#include <wx/dataview.h>
#include <rooms/FlagDataViewModel.h>
#include <landstalker/main/GameData.h>

class ChestDialog : public wxDialog
{
public:
	ChestDialog(wxWindow* parent, uint16_t room, std::shared_ptr<Landstalker::GameData> gd);
private:
	bool TransferDataFromWindow() override;
	void UpdateUI();
	wxCheckBox* m_ctrl_chests_enabled;
	wxDataViewCtrl* m_ctrl_chest_list;
	ChestFlagViewModel* m_model;
};

#endif // _CHEST_DIALOG_H_
