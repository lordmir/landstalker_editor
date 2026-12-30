#ifndef _CHARACTER_SFX_FRAME_H_
#define _CHARACTER_SFX_FRAME_H_

#include <landstalker/main/GameData.h>
#include <main/EditorFrame.h>
#include <script/CharacterSfxCtrl.h>


class CharacterSfxEditorFrame : public EditorFrame
{
public:
	CharacterSfxEditorFrame(wxWindow* parent, ImageList* imglst);

	bool Open(int chr = -1);
	virtual void SetGameData(std::shared_ptr<Landstalker::GameData> gd);
	virtual void ClearGameData();

private:
	virtual void InitMenu(wxMenuBar& menu, ImageList& ilist) const;
	virtual void OnMenuClick(wxMenuEvent& evt);

	void OnExportYml();
	void OnImportYml();

	CharacterSfxEditorCtrl* m_editor = nullptr;
};


#endif // _CHARACTER_SFX_FRAME_H_
