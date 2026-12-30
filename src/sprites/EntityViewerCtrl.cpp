#include <main/ImageBufferWx.h>
#include <algorithm>
#include <sprites/EntityViewerCtrl.h>
#include <wx/dcbuffer.h>

wxBEGIN_EVENT_TABLE(EntityViewerCtrl, wxHVScrolledWindow)
EVT_PAINT(EntityViewerCtrl::OnPaint)
EVT_SIZE(EntityViewerCtrl::OnSize)
wxEND_EVENT_TABLE()

EntityViewerCtrl::EntityViewerCtrl(wxWindow* parent)
	: wxHVScrolledWindow(parent),
	  m_rows(36),
	  m_columns(36),
	  m_timer(this)
{
	SetBackgroundStyle(wxBG_STYLE_PAINT);
	SetRowColumnCount(m_rows, m_columns);
	Bind(wxEVT_TIMER, &EntityViewerCtrl::OnTimer, this, m_timer.GetId());
}

EntityViewerCtrl::~EntityViewerCtrl()
{
	if (m_timer.IsRunning())
	{
		m_timer.Stop();
	}
	Unbind(wxEVT_TIMER, &EntityViewerCtrl::OnTimer, this, m_timer.GetId());
}

void EntityViewerCtrl::SetGameData(std::shared_ptr<Landstalker::GameData> gd)
{
	if (m_gd && m_gd != gd) ClearGameData();
	m_gd = gd;
}

void EntityViewerCtrl::ClearGameData()
{
	Pause();
	m_gd.reset();
	m_sprite_id = -1;
	m_animation = m_frame = 0;
	m_sprite.reset();
	m_palette.reset();
	InvalidateFrame();
}

void EntityViewerCtrl::SetActivePalette(const std::shared_ptr<Landstalker::Palette> pal)
{
	m_palette = pal;
	InvalidateFrame();
}

bool EntityViewerCtrl::IsPlaying() const
{
	return m_playing;
}

void EntityViewerCtrl::Play()
{
	if (!m_gd || !m_sprite || m_sprite_id < 0 || m_playing) return;
	const auto data = m_gd->GetSpriteData();
	if (!data->IsSprite(m_sprite_id) || m_animation < 0 || m_animation >= static_cast<int>(data->GetSpriteAnimationCount(m_sprite_id))) return;
	m_playing = m_timer.Start(1000 * m_speed / 30);
}

void EntityViewerCtrl::Pause()
{
	if (m_timer.IsRunning())
	{
		m_timer.Stop();
	}
	m_playing = false;
}

int EntityViewerCtrl::GetAnimSpeed() const
{
	return m_speed;
}

void EntityViewerCtrl::SetAnimSpeed(int speed)
{
	speed = std::clamp(speed, 1, 10);
	if (speed == m_speed) return;
	m_speed = speed;
	if (m_timer.IsRunning())
	{
		m_playing = m_timer.Start(1000 * m_speed / 30);
	}
}

void EntityViewerCtrl::SetAnimation(int anim)
{
	if (!m_gd || m_sprite_id < 0 || anim < 0 || anim > 255 || !m_gd->GetSpriteData()->GetSpriteFrame(m_sprite_id, anim, 0)) return;
	m_animation = anim;
	m_frame = 0;
	UpdateSprite();
}

int EntityViewerCtrl::GetAnimationFrame() const
{
	return m_frame;
}

void EntityViewerCtrl::SetAnimationFrame(int frame)
{
	if (!m_gd || m_sprite_id < 0 || frame < 0 || frame > 255 || !m_gd->GetSpriteData()->GetSpriteFrame(m_sprite_id, m_animation, frame)) return;
	m_frame = frame;
	UpdateSprite();
}

void EntityViewerCtrl::SetPixelSize(int size)
{
	size = std::clamp(size, 1, 8);
	if (size == m_pixelsize) return;
	m_pixelsize = size;
	wxVarHScrollHelper::RefreshAll();
	wxVarVScrollHelper::RefreshAll();
}

void EntityViewerCtrl::Open(uint8_t entity, uint8_t animation, std::shared_ptr<Landstalker::Palette> pal)
{
	if (!m_gd || !m_gd->GetSpriteData()->IsEntity(entity)) return;
	OpenSprite(m_gd->GetSpriteData()->GetSpriteFromEntity(entity), animation, pal);
	if (m_gd->GetSpriteData()->IsEntityItem(entity)) Pause();
}

void EntityViewerCtrl::OpenSprite(uint8_t sprite, uint8_t animation, std::shared_ptr<Landstalker::Palette> pal)
{
	Pause();
	m_sprite_id = sprite;
	m_animation = animation;
	m_frame = 0;
	m_palette = pal;
	UpdateSprite(true);
	if (m_sprite) Play();
}

void EntityViewerCtrl::Open(uint8_t entity, std::shared_ptr<Landstalker::Palette> pal)
{
	const auto data = m_gd ? m_gd->GetSpriteData() : nullptr;
	if (!data || !data->IsEntity(entity) || !data->IsSprite(data->GetSpriteFromEntity(entity)))
	{
		Open(nullptr, nullptr);
		return;
	}
	const auto animation = data->GetDefaultEntityAnimationId(entity);
	if (data->IsEntityItem(entity))
	{
		// Resolve the item pose directly while keeping manual frame selection available.
		Pause();
		m_sprite_id = data->GetSpriteFromEntity(entity);
		m_animation = animation;
		m_frame = data->GetDefaultEntityFrameId(entity);
		m_palette = pal;
		UpdateSprite(true);
		return;
	}
	Open(entity, animation, pal);
}

void EntityViewerCtrl::Open(std::shared_ptr<Landstalker::SpriteFrame> frame, std::shared_ptr<Landstalker::Palette> pal)
{
	Pause();
	m_sprite_id = -1;
	m_animation = m_frame = 0;
	m_sprite = frame;
	m_palette = pal;
	InvalidateFrame();
}

wxCoord EntityViewerCtrl::OnGetRowHeight(size_t /*row*/) const
{
	return m_pixelsize * Landstalker::SpriteFrame::SubSprite::TILE_HEIGHT;
}

wxCoord EntityViewerCtrl::OnGetColumnWidth(size_t /*column*/) const
{
	return m_pixelsize * Landstalker::SpriteFrame::SubSprite::TILE_WIDTH;
}

void EntityViewerCtrl::InvalidateFrame()
{
	m_bitmap = wxNullBitmap;
	Refresh(false);
}

void EntityViewerCtrl::OnDraw(wxDC& dc)
{
	dc.SetBackground(wxBrush(wxColor(32, 32, 32)));
	dc.Clear();
	if (!m_sprite || !m_palette || !m_palette->ColourInRange(15)) return;
	const int w = m_sprite->GetWidth(), h = m_sprite->GetHeight();
	if (w <= 0 || h <= 0) return;
	const auto pos = SpriteToScreenXY({m_sprite->GetLeft(), m_sprite->GetTop()});
	const wxSize size(w * m_pixelsize, h * m_pixelsize);
	wxRect clip;
	if (dc.GetClippingBox(clip) && !clip.Intersects(wxRect(pos, size))) return;
	if (!m_bitmap.IsOk())
	{
		ImageBufferWx image(w, h);
		image.InsertSprite(-m_sprite->GetLeft(), -m_sprite->GetTop(), 0, *m_sprite);
		m_bitmap = wxBitmap(image.MakeImage({m_palette}, true));
	}
	if (!m_bitmap.IsOk()) return;
	wxMemoryDC source(m_bitmap);
	dc.StretchBlit(pos, size, &source, {0, 0}, {w, h}, wxCOPY, true);
}

void EntityViewerCtrl::OnPaint(wxPaintEvent& /*evt*/)
{
	wxAutoBufferedPaintDC dc(this);
	this->PrepareDC(dc);
	this->OnDraw(dc);
}

void EntityViewerCtrl::OnSize(wxSizeEvent& evt)
{
	// wxHVScrolledWindow updates both scrollbars after the size handler returns.
	evt.Skip();
	const auto size = GetClientSize();
	const int visibleRows = size.y / OnGetRowHeight(0);
	const int visibleColumns = size.x / OnGetColumnWidth(0);
	ScrollToRow(std::max(0, (m_rows - visibleRows) / 2 - 4));
	ScrollToColumn(std::max(0, (m_columns - visibleColumns) / 2 - 1));
}

void EntityViewerCtrl::OnTimer(wxTimerEvent& /*evt*/)
{
	if (!m_gd || !m_sprite || !m_playing || !IsShownOnScreen()) return;
	const auto data = m_gd->GetSpriteData();
	if (m_sprite_id < 0 || !data->IsSprite(m_sprite_id) || m_animation < 0 ||
	    m_animation >= static_cast<int>(data->GetSpriteAnimationCount(m_sprite_id)))
	{
		Pause();
		return;
	}
	const int count = data->GetSpriteAnimationFrameCount(m_sprite_id, m_animation);
	if (count == 1 && m_frame == 0) return;
	m_frame = (m_frame + 1 < count) ? m_frame + 1 : 0;
	UpdateSprite();
}

wxPoint EntityViewerCtrl::SpriteToScreenXY(const wxPoint& point) const
{
	return wxPoint((point.x + 0x80) * m_pixelsize, (point.y + 0x80) * m_pixelsize);
}

wxRect EntityViewerCtrl::FrameBounds() const
{
	if (!m_sprite) return {};
	const auto pos = SpriteToScreenXY({m_sprite->GetLeft(), m_sprite->GetTop()});
	return {wxVarHScrollHelper::CalcScrolledPosition(pos.x), wxVarVScrollHelper::CalcScrolledPosition(pos.y),
	        m_sprite->GetWidth() * m_pixelsize, m_sprite->GetHeight() * m_pixelsize};
}

void EntityViewerCtrl::UpdateSprite(bool force)
{
	const auto entry = m_gd && m_sprite_id >= 0 ?
		m_gd->GetSpriteData()->GetSpriteFrame(m_sprite_id, m_animation, m_frame) : nullptr;
	auto frame = entry ? entry->GetData() : nullptr;
	if (!frame) Pause();
	if (force || frame != m_sprite)
	{
		// Clear the old pose too when the animation changes size or origin.
		wxRect dirty = FrameBounds();
		m_sprite = frame;
		m_bitmap = wxNullBitmap;
		dirty.Union(FrameBounds()).Intersect(GetClientRect());
		if (!dirty.IsEmpty()) RefreshRect(dirty, false);
	}
}
