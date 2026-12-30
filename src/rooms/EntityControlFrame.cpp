#include <rooms/EntityControlFrame.h>
#include <landstalker/misc/Utils.h>
#include <rooms/RoomViewerFrame.h>

wxDEFINE_EVENT(EVT_ENTITY_SELECT, wxCommandEvent);
wxDEFINE_EVENT(EVT_ENTITY_OPEN_PROPERTIES, wxCommandEvent);
wxDEFINE_EVENT(EVT_ENTITY_ADD, wxCommandEvent);
wxDEFINE_EVENT(EVT_ENTITY_DELETE, wxCommandEvent);
wxDEFINE_EVENT(EVT_ENTITY_MOVE_UP, wxCommandEvent);
wxDEFINE_EVENT(EVT_ENTITY_MOVE_DOWN, wxCommandEvent);

EntityControlFrame::EntityControlFrame(RoomViewerFrame* parent, ImageList* imglst)
    : SelectionControlFrame(parent, imglst, true),
    m_rvf(parent)
{
}

void EntityControlFrame::SetEntities(const std::vector<Landstalker::Entity>& entities)
{
    m_entities = entities;
    m_ctrl_add->Enable(m_entities.size() < 15);
    UpdateUI();
}

void EntityControlFrame::ResetEntities()
{
    m_entities.clear();
    m_ctrl_add->Disable();
    UpdateUI();
}

int EntityControlFrame::GetMaxSelection() const
{
    return m_entities.size();
}

void EntityControlFrame::Select()
{
    FireEvent(EVT_ENTITY_SELECT);
}

void EntityControlFrame::OpenElement()
{
    FireEvent(EVT_ENTITY_OPEN_PROPERTIES);
}

bool EntityControlFrame::HandleKeyPress(unsigned int key, unsigned int modifiers)
{
    return m_rvf->HandleKeyDown(key, modifiers);
}

void EntityControlFrame::Add()
{
    FireEvent(EVT_ENTITY_ADD);
}

void EntityControlFrame::Delete()
{
    FireEvent(EVT_ENTITY_DELETE);
}

void EntityControlFrame::MoveUp()
{
    FireEvent(EVT_ENTITY_MOVE_UP);
}

void EntityControlFrame::MoveDown()
{
    FireEvent(EVT_ENTITY_MOVE_DOWN);
}

std::wstring EntityControlFrame::MakeLabel(int index) const
{
    return Landstalker::StrWPrintf(L"%02d: (%04.1f, %04.1f, %04.1f) %ls", index + 1, m_entities[index].GetXDbl(),
        m_entities[index].GetYDbl(), m_entities[index].GetZDbl(), m_entities[index].GetTypeName().c_str());
}
