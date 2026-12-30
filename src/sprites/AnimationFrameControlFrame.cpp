#include <sprites/AnimationFrameControlFrame.h>

#include <sprites/SpriteEditorFrame.h>


wxDEFINE_EVENT(EVT_ANIMATION_FRAME_SELECT, wxCommandEvent);
wxDEFINE_EVENT(EVT_ANIMATION_FRAME_ADD, wxCommandEvent);
wxDEFINE_EVENT(EVT_ANIMATION_FRAME_DELETE, wxCommandEvent);
wxDEFINE_EVENT(EVT_ANIMATION_FRAME_MOVE_UP, wxCommandEvent);
wxDEFINE_EVENT(EVT_ANIMATION_FRAME_MOVE_DOWN, wxCommandEvent);
wxDEFINE_EVENT(EVT_ANIMATION_FRAME_CHANGE, wxCommandEvent);

AnimationFrameControlFrame::AnimationFrameControlFrame(SpriteEditorFrame* parent, ImageList* imglst)
	: SelectionControlFrame(parent, imglst),
	  m_sprite_id(0xFF),
	  m_anim_id(0xFF)
{
}

AnimationFrameControlFrame::~AnimationFrameControlFrame()
{
}

void AnimationFrameControlFrame::SetAnimation(uint8_t sprite_id, uint8_t anim_id)
{
	m_sprite_id = sprite_id;
	m_anim_id = anim_id;
	m_frames.clear();
	if (m_gd)
	{
		const auto& namelist = m_gd->GetSpriteData()->GetSpriteAnimationFrames(sprite_id, anim_id);
		m_frames = std::vector<wxString>(namelist.cbegin(), namelist.cend());
	}
	UpdateUI();
}

void AnimationFrameControlFrame::ResetAnimation()
{
	m_frames.clear();
	UpdateUI();
}

int AnimationFrameControlFrame::GetMaxSelection() const
{
	return m_frames.size();
}

void AnimationFrameControlFrame::SetGameData(std::shared_ptr<Landstalker::GameData> gd)
{
	m_gd = gd;
}

void AnimationFrameControlFrame::ClearGameData()
{
	m_gd.reset();
}

void AnimationFrameControlFrame::Select()
{
	FireEvent(EVT_ANIMATION_FRAME_SELECT);
}

void AnimationFrameControlFrame::Add()
{
	FireEvent(EVT_ANIMATION_FRAME_ADD);
}

void AnimationFrameControlFrame::Delete()
{
	FireEvent(EVT_ANIMATION_FRAME_DELETE);
}

void AnimationFrameControlFrame::MoveUp()
{
	FireEvent(EVT_ANIMATION_FRAME_MOVE_UP);
}

void AnimationFrameControlFrame::MoveDown()
{
	FireEvent(EVT_ANIMATION_FRAME_MOVE_DOWN);
}

void AnimationFrameControlFrame::OpenElement()
{
	FireEvent(EVT_ANIMATION_FRAME_CHANGE);
}

std::wstring AnimationFrameControlFrame::MakeLabel(int index) const
{
	if (m_gd)
	{
		return m_gd->GetSpriteData()->GetSpriteAnimationFrameDisplayName(m_sprite_id, m_anim_id, index, m_frames.at(index).ToStdString());
	}
	return m_frames.at(index).ToStdWstring();
}

bool AnimationFrameControlFrame::HandleKeyPress(unsigned int key, unsigned int modifiers)
{
	if (modifiers != wxMOD_NONE) return false;
	if (key == WXK_DELETE) Delete();
	else if (key == WXK_INSERT) Add();
	else return false;
	return true;
}
