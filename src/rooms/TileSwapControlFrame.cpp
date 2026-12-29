#include <rooms/TileSwapControlFrame.h>
#include <landstalker/misc/Utils.h>
#include <rooms/RoomViewerFrame.h>

wxDEFINE_EVENT(EVT_TILESWAP_UPDATE, wxCommandEvent);
wxDEFINE_EVENT(EVT_TILESWAP_SELECT, wxCommandEvent);
wxDEFINE_EVENT(EVT_TILESWAP_OPEN_PROPERTIES, wxCommandEvent);
wxDEFINE_EVENT(EVT_TILESWAP_ADD, wxCommandEvent);
wxDEFINE_EVENT(EVT_TILESWAP_DELETE, wxCommandEvent);
wxDEFINE_EVENT(EVT_TILESWAP_MOVE_UP, wxCommandEvent);
wxDEFINE_EVENT(EVT_TILESWAP_MOVE_DOWN, wxCommandEvent);

wxDEFINE_EVENT(EVT_DOOR_UPDATE, wxCommandEvent);
wxDEFINE_EVENT(EVT_DOOR_SELECT, wxCommandEvent);
wxDEFINE_EVENT(EVT_DOOR_OPEN_PROPERTIES, wxCommandEvent);
wxDEFINE_EVENT(EVT_DOOR_ADD, wxCommandEvent);
wxDEFINE_EVENT(EVT_DOOR_DELETE, wxCommandEvent);
wxDEFINE_EVENT(EVT_DOOR_MOVE_UP, wxCommandEvent);
wxDEFINE_EVENT(EVT_DOOR_MOVE_DOWN, wxCommandEvent);

TileSwapControlFrame::TileSwapControlFrame(RoomViewerFrame* parent, ImageList* imglst)
	: SelectionControlFrame(parent, imglst, true),
	  m_rvf(parent),
	  m_selected(ID::TILESWAP),
	  m_mode(RoomEdit::Mode::NORMAL),
	  m_roomnum(0xFFFF)
{
	m_swap_btn = new wxBitmapToggleButton(this, static_cast<int>(ID::TILESWAP), imglst->GetImage("map_edit_tileswaps"), wxDefaultPosition, {24, -1});
	m_door_btn = new wxBitmapToggleButton(this, static_cast<int>(ID::DOOR), imglst->GetImage("map_edit_doors"), wxDefaultPosition, { 24, -1 });
	m_swap_btn->SetToolTip("Edit Tileswap");
	m_door_btn->SetToolTip("Edit Doors");
	m_buttons_boxsizer->Add(m_swap_btn, 0, wxLEFT, 5);
	m_buttons_boxsizer->Add(m_door_btn, 0, 0, 0);
	UpdateUI();

	m_swap_btn->Bind(wxEVT_TOGGLEBUTTON, &TileSwapControlFrame::OnToggle, this);
	m_door_btn->Bind(wxEVT_TOGGLEBUTTON, &TileSwapControlFrame::OnToggle, this);
}

void TileSwapControlFrame::SetGameData(std::shared_ptr<Landstalker::GameData> gd)
{
	m_gd = gd;
}

void TileSwapControlFrame::ClearGameData()
{
	m_gd.reset();
}

void TileSwapControlFrame::SetSwaps(const std::vector<Landstalker::TileSwap>& swaps, const std::vector<Landstalker::Door>& doors, uint16_t roomnum)
{
	m_swaps = swaps;
	m_doors = doors;
	if (roomnum != m_roomnum)
	{
		SetSelected(-1);
		if (m_swaps.empty() && !m_doors.empty())
		{
			m_selected = ID::DOOR;
		}
		else if (m_doors.empty())
		{
			m_selected = ID::TILESWAP;
		}
		m_roomnum = roomnum;
	}
	UpdateUI();
}

void TileSwapControlFrame::ResetSwaps()
{
	m_roomnum = 0xFFFF;
	m_swaps.clear();
	m_doors.clear();
	m_selected = ID::TILESWAP;
	UpdateUI();
}

void TileSwapControlFrame::SetPage(TileSwapControlFrame::ID id)
{
	if (id == m_selected) return;
	SetSelected(-1);
	m_selected = id;
	UpdateUI();
}

TileSwapControlFrame::ID TileSwapControlFrame::GetPage() const
{
	return m_selected;
}

int TileSwapControlFrame::GetMaxSelection() const
{
	return (m_selected == ID::TILESWAP) ? m_swaps.size() : m_doors.size();
}

void TileSwapControlFrame::SetMode(RoomEdit::Mode mode)
{
	if (m_mode == mode) return;
	m_mode = mode;
	UpdateUI();
}

void TileSwapControlFrame::Select()
{
	(m_selected == ID::TILESWAP) ? FireEvent(EVT_TILESWAP_SELECT) : FireEvent(EVT_DOOR_SELECT);
}

void TileSwapControlFrame::Add()
{
	(m_selected == ID::TILESWAP) ? FireEvent(EVT_TILESWAP_ADD) : FireEvent(EVT_DOOR_ADD);
}

void TileSwapControlFrame::Delete()
{
	(m_selected == ID::TILESWAP) ? FireEvent(EVT_TILESWAP_DELETE) : FireEvent(EVT_DOOR_DELETE);
}

void TileSwapControlFrame::MoveUp()
{
	(m_selected == ID::TILESWAP) ? FireEvent(EVT_TILESWAP_MOVE_UP) : FireEvent(EVT_DOOR_MOVE_UP);
}

void TileSwapControlFrame::MoveDown()
{
	(m_selected == ID::TILESWAP) ? FireEvent(EVT_TILESWAP_MOVE_DOWN) : FireEvent(EVT_DOOR_MOVE_DOWN);
}

void TileSwapControlFrame::OpenElement()
{
	(m_selected == ID::TILESWAP) ? FireEvent(EVT_TILESWAP_OPEN_PROPERTIES) : FireEvent(EVT_DOOR_OPEN_PROPERTIES);
}

bool TileSwapControlFrame::HandleKeyPress(unsigned int key, unsigned int modifiers)
{
	return m_rvf->HandleKeyDown(key, modifiers);
}

void TileSwapControlFrame::UpdateOtherControls()
{
	m_ctrl_add->Enable(m_selected == ID::DOOR || m_swaps.size() < 32);
	m_door_btn->SetValue(m_door_btn->GetId() == static_cast<int>(m_selected));
	m_swap_btn->SetValue(m_swap_btn->GetId() == static_cast<int>(m_selected));
}

std::wstring TileSwapControlFrame::MakeLabel(int index) const
{
	if (m_selected == ID::TILESWAP)
	{
		if (index >= static_cast<int>(m_swaps.size()))
		{
			return L"<Invalid>";
		}
		if (!m_swaps[index].active)
		{
			return Landstalker::StrWPrintf(L"%02d: <Inactive>", index + 1);
		}
		if (m_mode == RoomEdit::Mode::BACKGROUND || m_mode == RoomEdit::Mode::FOREGROUND)
		{
			int offsetx = 0, offsety = 0;
			if (m_gd)
			{
				auto map = m_gd->GetRoomData()->GetMapForRoom(m_roomnum);
				if (map && map->GetData())
				{
					offsetx = map->GetData()->GetLeft() - (m_mode == RoomEdit::Mode::FOREGROUND ? 1 : 0);
					offsety = map->GetData()->GetTop();
				}
			}
			return Landstalker::StrWPrintf(L"%02d: M%01d (%02d, %02d) -> (%02d, %02d) %02dx%02d", m_swaps[index].trigger,
				static_cast<int>(m_swaps[index].mode),
				m_swaps[index].map.src_x - offsetx, m_swaps[index].map.src_y - offsety,
				m_swaps[index].map.dst_x - offsetx, m_swaps[index].map.dst_y - offsety,
				m_swaps[index].map.width, m_swaps[index].map.height);
		}
		else
		{
			return Landstalker::StrWPrintf(L"%02d: H (%02d, %02d) -> (%02d, %02d) %02dx%02d", m_swaps[index].trigger,
				m_swaps[index].heightmap.src_x, m_swaps[index].heightmap.src_y,
				m_swaps[index].heightmap.dst_x, m_swaps[index].heightmap.dst_y,
				m_swaps[index].heightmap.width, m_swaps[index].heightmap.height);
		}
	}
	else
	{
		const auto& names = Landstalker::Door::SIZE_NAMES;
		const auto size = names.find(m_doors[index].size);
		const std::string door_sz_name = size == names.end() ? "Unknown size" : size->second;
		return Landstalker::StrWPrintf(L"%02d: (%02d, %02d) %ls", index + 1, m_doors[index].x, m_doors[index].y,
			std::wstring(door_sz_name.cbegin(), door_sz_name.cend()).c_str());
	}
}

void TileSwapControlFrame::OnToggle(wxCommandEvent& evt)
{
	const auto page = static_cast<ID>(evt.GetId());
	if (page == m_selected)
	{
		UpdateOtherControls();
		return;
	}
	if (GetSelected() > 0)
	{
		SetSelected(-1);
		Select();
	}
	SetPage(page);
}
