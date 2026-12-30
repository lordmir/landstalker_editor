#ifndef _ROOM_CONSTANTS_FRAME_H_
#define _ROOM_CONSTANTS_FRAME_H_

#include <landstalker/main/GameData.h>
#include <main/EditorFrame.h>
#include <rooms/RoomConstantsCtrl.h>

class RoomConstantsEditorFrame : public EditorFrame
{
public:
	RoomConstantsEditorFrame(wxWindow* parent, ImageList* imglst);
	virtual ~RoomConstantsEditorFrame();

	bool Open(int row = -1);
	virtual void SetGameData(std::shared_ptr<Landstalker::GameData> gd);
	virtual void ClearGameData();

	void CommitPendingEdits() override;
private:
	void InitProperties(wxPropertyGridManager& props) const override;

	wxAuiManager m_mgr;
	RoomConstantsEditorCtrl* m_editor = nullptr;
};

#endif // _ROOM_CONSTANTS_FRAME_H_
