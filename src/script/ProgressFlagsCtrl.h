#ifndef _PROGRESS_FLAGS_CTRL_H_
#define _PROGRESS_FLAGS_CTRL_H_

#include <memory>

#include <wx/wx.h>
#include <wx/dataview.h>

#include <landstalker/main/GameData.h>
#include <script/ProgressFlagsDataViewModel.h>

class ProgressFlagsEditorCtrl : public wxPanel
{
public:

	ProgressFlagsEditorCtrl(wxWindow* parent);
	void CommitPendingEdits();

	virtual void SetGameData(std::shared_ptr<Landstalker::GameData> gd);
	virtual void ClearGameData();

	void Open(int quest = -1, int prog = -1);
	void ImportYaml(const std::string& yaml);

	void AddQuest();
	void DeleteQuest();
	void AppendRow();
	void InsertRow();
	void DeleteRow();
	void MoveRowUp();
	void MoveRowDown();

private:
	int SelectedRow() const;
	void SelectRow(int row);
	void UpdateButtonStates();

	wxDataViewCtrl* m_dvc_ctrl;
	ProgressFlagsDataViewModel* m_model;

	wxButton* m_append_button = nullptr;
	wxButton* m_insert_button = nullptr;
	wxButton* m_delete_button = nullptr;
	wxButton* m_move_up_button = nullptr;
	wxButton* m_move_down_button = nullptr;
	wxButton* m_new_quest_button = nullptr;
	wxButton* m_delete_quest_button = nullptr;

	std::shared_ptr<Landstalker::GameData> m_gd;

};

#endif // _PROGRESS_FLAGS_CTRL_H_
