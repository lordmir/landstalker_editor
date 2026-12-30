#ifndef _PROGRESS_FLAGS_FRAME_H_
#define _PROGRESS_FLAGS_FRAME_H_

#include <landstalker/main/GameData.h>
#include <main/EditorFrame.h>
#include <script/ProgressFlagsCtrl.h>


class ProgressFlagsEditorFrame : public EditorFrame
{
public:

	ProgressFlagsEditorFrame(wxWindow* parent, ImageList* imglst);

	bool Open(int quest = -1, int row = -1);
	void SetGameData(std::shared_ptr<Landstalker::GameData> gd) override;
	void ClearGameData() override;
	void CommitPendingEdits() override;

private:
	void InitProperties(wxPropertyGridManager& props) const override;
	void InitMenu(wxMenuBar& menu, ImageList& ilist) const override;
	void OnMenuClick(wxMenuEvent& evt) override;
	void OnExportYml();
	void OnImportYml();

	ProgressFlagsEditorCtrl* m_editor = nullptr;
};

#endif // _PROGRESS_FLAGS_FRAME_H_
