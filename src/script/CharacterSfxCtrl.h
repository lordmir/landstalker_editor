#ifndef _CHARACTER_SFX_CTRL_H_
#define _CHARACTER_SFX_CTRL_H_

#include <memory>

#include <wx/wx.h>
#include <wx/dataview.h>

#include <landstalker/main/GameData.h>
#include <script/CharacterSfxDataViewModel.h>

class CharacterSfxEditorCtrl : public wxPanel
{
public:

	CharacterSfxEditorCtrl(wxWindow* parent);

	virtual void SetGameData(std::shared_ptr<Landstalker::GameData> gd);
	virtual void ClearGameData();

	void Open(int chr = -1);
	void RefreshData();
private:

	wxDataViewCtrl* m_dvc_ctrl;
	CharacterSfxDataViewModel* m_model;
};

#endif // _CHARACTER_SFX_CTRL_H_
