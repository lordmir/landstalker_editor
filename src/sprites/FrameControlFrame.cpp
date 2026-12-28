#include <sprites/FrameControlFrame.h>

#include <sprites/SpriteEditorFrame.h>

wxDEFINE_EVENT(EVT_FRAME_SELECT, wxCommandEvent);
wxDEFINE_EVENT(EVT_FRAME_ADD, wxCommandEvent);
wxDEFINE_EVENT(EVT_FRAME_DELETE, wxCommandEvent);

FrameControlFrame::FrameControlFrame(SpriteEditorFrame* parent, ImageList* imglst)
	: SelectionControlFrame(parent, imglst),
	  m_sprite_id(0xFF)
{
	m_ctrl_move_up->Hide();
	m_ctrl_move_down->Hide();
}

FrameControlFrame::~FrameControlFrame()
{
}

void FrameControlFrame::SetSprite(uint8_t sprite_id)
{
	m_sprite_id = sprite_id;
	m_frames.clear();
	if (m_gd)
	{
		const auto& namelist = m_gd->GetSpriteData()->GetSpriteFrames(sprite_id);
		m_frames = std::vector<wxString>(namelist.cbegin(), namelist.cend());
	}
	UpdateUI();
}

void FrameControlFrame::ResetSprite()
{
	m_frames.clear();
	UpdateUI();
}

int FrameControlFrame::GetMaxSelection() const
{
	return m_frames.size();
}

void FrameControlFrame::SetGameData(std::shared_ptr<Landstalker::GameData> gd)
{
	m_gd = gd;
}

void FrameControlFrame::ClearGameData()
{
	m_gd = nullptr;
}

void FrameControlFrame::Select()
{
	FireEvent(EVT_FRAME_SELECT);
}

void FrameControlFrame::Add()
{
	FireEvent(EVT_FRAME_ADD);
}

void FrameControlFrame::Delete()
{
	FireEvent(EVT_FRAME_DELETE);
}

void FrameControlFrame::MoveUp()
{
}

void FrameControlFrame::MoveDown()
{
}

void FrameControlFrame::OpenElement()
{
	Select();
}

std::wstring FrameControlFrame::MakeLabel(int index) const
{
	if (m_gd)
	{
		return m_gd->GetSpriteData()->GetSpriteFrameDisplayName(m_sprite_id, m_frames[index].ToStdString());
	}
	return m_frames[index].ToStdWstring();
}

bool FrameControlFrame::HandleKeyPress(unsigned int key, unsigned int modifiers)
{
	if (modifiers != wxMOD_NONE) return false;
	if (key == WXK_DELETE) Delete();
	else if (key == WXK_INSERT) Add();
	else return false;
	return true;
}
