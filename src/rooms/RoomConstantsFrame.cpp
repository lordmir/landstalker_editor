#include <rooms/RoomConstantsFrame.h>

RoomConstantsEditorFrame::RoomConstantsEditorFrame(wxWindow* parent, ImageList* imglst)
	: EditorFrame(parent, wxID_ANY, imglst)
{
	m_mgr.SetManagedWindow(this);
	m_editor = new RoomConstantsEditorCtrl(this, imglst);

	m_mgr.AddPane(m_editor, wxAuiPaneInfo().CenterPane());
	m_mgr.Update();
}

RoomConstantsEditorFrame::~RoomConstantsEditorFrame()
{
	m_mgr.UnInit();
}

bool RoomConstantsEditorFrame::Open(int row)
{
	if (m_gd)
	{
		// Rooms can be added while this page is closed, so refresh before showing to
		// pick up any new entries in the room dropdown.
		m_editor->RefreshData();
		m_editor->Open(row);

		FireEvent(EVT_PROPERTIES_UPDATE);
		return true;
	}
	return false;
}

void RoomConstantsEditorFrame::SetGameData(std::shared_ptr<Landstalker::GameData> gd)
{
	m_gd = gd && gd->GetRoomData() ? gd : nullptr;
	m_editor->SetGameData(m_gd);
}

void RoomConstantsEditorFrame::ClearGameData()
{
	m_editor->ClearGameData();
	m_gd.reset();

	FireEvent(EVT_PROPERTIES_UPDATE);
}

void RoomConstantsEditorFrame::CommitPendingEdits()
{
	m_editor->CommitPendingEdits();
}

void RoomConstantsEditorFrame::InitProperties(wxPropertyGridManager& props) const
{
	if (props.GetGrid()) props.GetGrid()->Clear();
	EditorFrame::InitProperties(props);
}
