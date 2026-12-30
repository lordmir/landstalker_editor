#ifndef _SCRIPT_EDITOR_FRAME_H_
#define _SCRIPT_EDITOR_FRAME_H_

#include <landstalker/main/GameData.h>
#include <main/EditorFrame.h>
#include <script/ScriptEditorCtrl.h>


class ScriptEditorFrame : public EditorFrame
{
public:
	ScriptEditorFrame(wxWindow* parent, ImageList* imglst);
	void CommitPendingEdits() override;

	bool Open(int row = -1);
	virtual void SetGameData(std::shared_ptr<Landstalker::GameData> gd);
	virtual void ClearGameData();

private:
	void InitProperties(wxPropertyGridManager& props) const override;
	virtual void InitMenu(wxMenuBar& menu, ImageList& ilist) const;
	virtual void OnMenuClick(wxMenuEvent& evt);

	void TransferScript(bool importing, bool binary);

	ScriptEditorCtrl* m_editor = nullptr;
};

#endif // _SCRIPT_EDITOR_FRAME_H_
