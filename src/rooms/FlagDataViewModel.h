#ifndef _FLAG_DATA_VIEW_MODEL_H_
#define _FLAG_DATA_VIEW_MODEL_H_

#include <cstdint>
#include <memory>
#include <type_traits>
#include <misc/BaseDataViewModel.h>
#include <landstalker/main/GameData.h>
#include <landstalker/rooms/Flags.h>
#include <landstalker/rooms/Chests.h>
#include <landstalker/rooms/RoomDialogueTable.h>
#include <landstalker/rooms/WarpList.h>

class RoomFlagListModel : public BaseDataViewModel
{
public:
    virtual bool HasChanges() const = 0;
    std::shared_ptr<wxArrayString> flag_choices = std::make_shared<wxArrayString>();
};

template <class T>
class FlagDataViewModel : public RoomFlagListModel
{
public:
    FlagDataViewModel(uint16_t roomnum, std::shared_ptr<Landstalker::GameData> gd)
        : RoomFlagListModel(),
          m_roomnum(roomnum),
          m_gd(gd)
    {
    }

    virtual void Initialise() override
    {
        m_entities = m_gd->GetSpriteData()->GetRoomEntities(m_roomnum);
        InitData();
        m_original = m_data;
        Reset(GetRowCount());
    }

    bool HasChanges() const override { return m_data != m_original; }
    const std::vector<T>& GetData() const { return m_data; }

    virtual unsigned int GetColumnCount() const override
    {
        return 0;
    }

    virtual unsigned int GetRowCount() const override
    {
        return m_data.size();
    }

    virtual wxString GetColumnHeader(unsigned int col) const override
    {
        return wxString();
    }

    virtual wxArrayString GetColumnChoices(unsigned int col) const override
    {
        return wxArrayString();
    }

    virtual wxString GetColumnType(unsigned int col) const override
    {
        return "string";
    }

    virtual void GetValueByRow(wxVariant& variant, unsigned int row, unsigned int col) const override
    {
    }

    virtual bool GetAttrByRow(unsigned int row, unsigned int col, wxDataViewItemAttr& attr) const override
    {
        return false;
    }

    virtual bool SetValueByRow(const wxVariant& variant, unsigned int row, unsigned int col) override
    {
        return false;
    }

    bool IsEnabledByRow(unsigned int row, unsigned int col) const override
    {
        if (row >= GetRowCount()) return false;
        if constexpr (std::is_same_v<T, Landstalker::TileSwapFlag>)
            return col != 2 || !m_data[row].always;
        return true;
    }

    virtual bool DeleteRow(unsigned int row) override
    {
        if (row < m_data.size())
        {
            m_data.erase(m_data.begin() + row);
            Reset(GetRowCount());
            return true;
        }
        return false;
    }

    virtual bool AddRow(unsigned int row) override
    {
        if (row <= m_data.size())
        {
            m_data.insert(m_data.begin() + row, T(m_roomnum));
            Reset(GetRowCount());
            return true;
        }
        return false;
    }

    virtual bool SwapRows(unsigned int r1, unsigned int r2) override
    {
        if (r1 < m_data.size() && r2 < m_data.size() && r1 != r2)
        {
            std::swap(m_data[r1], m_data[r2]);
            RowChanged(r1);
            RowChanged(r2);
            return true;
        }
        return false;
    }

    virtual void InitControl(wxDataViewCtrl* ctrl) const override;

protected:

    virtual void InitData() = 0;

    uint16_t m_roomnum;
    std::shared_ptr<Landstalker::GameData> m_gd;
    std::vector<Landstalker::Entity> m_entities;
    std::vector<T> m_original;
    std::vector<T> m_data;
    const wxArrayString& FlagChoices() const
    {
        if (flag_choices->empty())
        {
            flag_choices->reserve(2048);
            for (unsigned i = 0; i < 2048; ++i)
                flag_choices->Add(m_gd->GetScriptData()->GetFlagDisplayName(i));
        }
        return *flag_choices;
    }
    mutable std::vector<wxArrayString> m_list;
};

class EntityVisibilityFlagViewModel : public FlagDataViewModel<Landstalker::EntityFlag>
{
public:
    EntityVisibilityFlagViewModel(uint16_t roomnum, std::shared_ptr<Landstalker::GameData> gd)
        : FlagDataViewModel<Landstalker::EntityFlag>(roomnum, gd) {}

    virtual void CommitData() override
    {
        m_gd->GetSpriteData()->SetEntityVisibilityFlagsForRoom(m_roomnum, m_data);
    }

protected:
    virtual void InitData() override
    {
        m_data = m_gd->GetSpriteData()->GetEntityVisibilityFlagsForRoom(m_roomnum);
    }
};

class OneTimeEventFlagViewModel : public FlagDataViewModel<Landstalker::OneTimeEventFlag>
{
public:
    OneTimeEventFlagViewModel(uint16_t roomnum, std::shared_ptr<Landstalker::GameData> gd)
        : FlagDataViewModel<Landstalker::OneTimeEventFlag>(roomnum, gd) {}

    virtual void CommitData() override
    {
        m_gd->GetSpriteData()->SetOneTimeEventFlagsForRoom(m_roomnum, m_data);
    }

protected:
    virtual void InitData() override
    {
        m_data = m_gd->GetSpriteData()->GetOneTimeEventFlagsForRoom(m_roomnum);
    }
};

class RoomClearFlagViewModel : public FlagDataViewModel<Landstalker::RoomClearFlag>
{
public:
    RoomClearFlagViewModel(uint16_t roomnum, std::shared_ptr<Landstalker::GameData> gd)
        : FlagDataViewModel<Landstalker::RoomClearFlag>(roomnum, gd) {}

    virtual void CommitData() override
    {
        m_gd->GetSpriteData()->SetMultipleEntityHideFlagsForRoom(m_roomnum, m_data);
    }

protected:
    virtual void InitData() override
    {
        m_data = m_gd->GetSpriteData()->GetMultipleEntityHideFlagsForRoom(m_roomnum);
    }
};

class LockedDoorFlagViewModel : public FlagDataViewModel<Landstalker::RoomClearFlag>
{
public:
    LockedDoorFlagViewModel(uint16_t roomnum, std::shared_ptr<Landstalker::GameData> gd)
        : FlagDataViewModel<Landstalker::RoomClearFlag>(roomnum, gd) {}

    virtual void CommitData() override
    {
        m_gd->GetSpriteData()->SetLockedDoorFlagsForRoom(m_roomnum, m_data);
    }

    virtual wxString GetColumnHeader(unsigned int col) const override;
    virtual unsigned int GetColumnCount() const override;

protected:
    virtual void InitData() override
    {
        m_data = m_gd->GetSpriteData()->GetLockedDoorFlagsForRoom(m_roomnum);
    }
};

class PermanentSwitchFlagViewModel : public FlagDataViewModel<Landstalker::RoomClearFlag>
{
public:
    PermanentSwitchFlagViewModel(uint16_t roomnum, std::shared_ptr<Landstalker::GameData> gd)
        : FlagDataViewModel<Landstalker::RoomClearFlag>(roomnum, gd) {}

    virtual void CommitData() override
    {
        m_gd->GetSpriteData()->SetPermanentSwitchFlagsForRoom(m_roomnum, m_data);
    }

    virtual wxString GetColumnHeader(unsigned int col) const override;
    virtual unsigned int GetColumnCount() const override;

protected:
    virtual void InitData() override
    {
        m_data = m_gd->GetSpriteData()->GetPermanentSwitchFlagsForRoom(m_roomnum);
    }
};

class SacredTreeFlagViewModel : public FlagDataViewModel<Landstalker::SacredTreeFlag>
{
public:
    SacredTreeFlagViewModel(uint16_t roomnum, std::shared_ptr<Landstalker::GameData> gd)
        : FlagDataViewModel<Landstalker::SacredTreeFlag>(roomnum, gd) {}

    virtual void CommitData() override
    {
        m_gd->GetSpriteData()->SetSacredTreeFlagsForRoom(m_roomnum, m_data);
    }

protected:
    virtual void InitData() override
    {
        m_data = m_gd->GetSpriteData()->GetSacredTreeFlagsForRoom(m_roomnum);
    }
};

class RoomTransitionFlagViewModel : public FlagDataViewModel<Landstalker::WarpList::Transition>
{
public:
    RoomTransitionFlagViewModel(uint16_t roomnum, std::shared_ptr<Landstalker::GameData> gd)
        : FlagDataViewModel<Landstalker::WarpList::Transition>(roomnum, gd) {}

    virtual void CommitData() override
    {
        m_gd->GetRoomData()->SetSrcTransitions(m_roomnum, m_data);
    }

protected:
    virtual void InitData() override
    {
        m_data = m_gd->GetRoomData()->GetSrcTransitions(m_roomnum);
    }
};

class ChestFlagViewModel : public FlagDataViewModel<Landstalker::ChestItem>
{
public:
    ChestFlagViewModel(uint16_t roomnum, std::shared_ptr<Landstalker::GameData> gd)
        : FlagDataViewModel<Landstalker::ChestItem>(roomnum, gd) {}

    unsigned int GetRowCount() const override { return m_enabled ? m_data.size() : 0; }
    bool HasChanges() const override
    {
        return m_enabled != m_initial_enabled || (m_enabled && FlagDataViewModel::HasChanges());
    }

    void CommitData() override
    {
        if (!HasChanges()) return;
        auto rooms = m_gd->GetRoomData();
        rooms->SetNoChestFlagForRoom(m_roomnum, !m_enabled);
        if (m_enabled) rooms->SetChestsForRoom(m_roomnum, m_data);
    }

    bool GetChestSetFlag() const { return m_enabled; }

    void SetChestSetFlag(bool enabled)
    {
        if (enabled == m_enabled) return;
        m_enabled = enabled;
        Reset(GetRowCount());
    }

protected:
    void InitData() override
    {
        auto rooms = m_gd->GetRoomData();
        m_initial_enabled = m_enabled = !rooms->GetNoChestFlagForRoom(m_roomnum);
        m_data = rooms->GetChestsForRoom(m_roomnum);
        m_data.resize(std::count_if(m_entities.begin(), m_entities.end(),
            [](const auto& ent) { return ent.GetType() == 0x12; }));
    }
private:
    bool m_initial_enabled = false;
    bool m_enabled = false;
};

class RoomDialogueFlagViewModel : public FlagDataViewModel<Landstalker::Character>
{
public:
    RoomDialogueFlagViewModel(uint16_t roomnum, std::shared_ptr<Landstalker::GameData> gd)
        : FlagDataViewModel<Landstalker::Character>(roomnum, gd) {}

    virtual void CommitData() override
    {
        m_gd->GetStringData()->SetRoomCharacters(m_roomnum, m_data);
    }

    virtual bool AddRow(unsigned int /*row*/) override
    {
        if (m_data.size() < 64)
        {
            m_data.insert(m_data.end(), Landstalker::Character());
            Reset(GetRowCount());
            return true;
        }
        return false;
    }

protected:
    virtual void InitData() override
    {
        m_data = m_gd->GetStringData()->GetRoomCharacters(m_roomnum);
        m_list.resize(1);
        m_list[0].clear();
        for (unsigned i = 0; i < 0x400; ++i)
        {
            m_list[0].Add(Landstalker::StrWPrintf("[%03X] %ls", i, m_gd->GetStringData()->GetCharacterDisplayName(i).c_str()));
        }
    }
};

class TileSwapFlagViewModel : public FlagDataViewModel<Landstalker::TileSwapFlag>
{
public:
    TileSwapFlagViewModel(uint16_t roomnum, std::shared_ptr<Landstalker::GameData> gd)
        : FlagDataViewModel<Landstalker::TileSwapFlag>(roomnum, gd)
    {}

    virtual void CommitData() override
    {
        m_gd->GetRoomData()->SetNormalTileSwaps(m_roomnum, m_data);
    }
protected:
    virtual void InitData() override
    {
        m_data = m_gd->GetRoomData()->GetNormalTileSwaps(m_roomnum);
    }
};

class LockedDoorTileSwapFlagViewModel : public FlagDataViewModel<Landstalker::TileSwapFlag>
{
public:
    LockedDoorTileSwapFlagViewModel(uint16_t roomnum, std::shared_ptr<Landstalker::GameData> gd)
        : FlagDataViewModel<Landstalker::TileSwapFlag>(roomnum, gd)
    {}

    virtual void CommitData() override
    {
        m_gd->GetRoomData()->SetLockedDoorTileSwaps(m_roomnum, m_data);
    }
protected:
    virtual void InitData() override
    {
        m_data = m_gd->GetRoomData()->GetLockedDoorTileSwaps(m_roomnum);
    }
};

class TreeWarpFlagViewModel : public FlagDataViewModel<Landstalker::TreeWarpFlag>
{
public:
    TreeWarpFlagViewModel(uint16_t roomnum, std::shared_ptr<Landstalker::GameData> gd)
        : FlagDataViewModel<Landstalker::TreeWarpFlag>(roomnum, gd)
    {}

    virtual void CommitData() override
    {
        if (m_data.size() >= 1)
        {
            m_gd->GetRoomData()->SetTreeWarp(m_data.at(0));
        }
        else
        {
            m_gd->GetRoomData()->ClearTreeWarp(m_roomnum);
        }
    }
protected:
    virtual void InitData() override
    {
        m_data.clear();
        if (m_gd->GetRoomData()->HasTreeWarpFlag(m_roomnum))
        {
            m_data.push_back(m_gd->GetRoomData()->GetTreeWarp(m_roomnum));
        }
        m_list.resize(1);
        m_list[0].clear();
        m_list[0].reserve(m_gd->GetRoomData()->GetRoomCount());
        for (std::size_t i = 0; i < m_gd->GetRoomData()->GetRoomCount(); ++i)
        {
            m_list[0].push_back(m_gd->GetRoomData()->GetRoomlist()[i]->GetDisplayName());
        }
    }
};

template <>
unsigned int FlagDataViewModel<Landstalker::EntityFlag>::GetColumnCount() const;

template <>
wxString FlagDataViewModel<Landstalker::EntityFlag>::GetColumnHeader(unsigned int col) const;

template <>
wxArrayString FlagDataViewModel<Landstalker::EntityFlag>::GetColumnChoices(unsigned int col) const;

template <>
wxString FlagDataViewModel<Landstalker::EntityFlag>::GetColumnType(unsigned int col) const;

template <>
void FlagDataViewModel<Landstalker::EntityFlag>::GetValueByRow(wxVariant& variant, unsigned int row, unsigned int col) const;

template <>
bool FlagDataViewModel<Landstalker::EntityFlag>::GetAttrByRow(unsigned int row, unsigned int col, wxDataViewItemAttr& attr) const;

template <>
bool FlagDataViewModel<Landstalker::EntityFlag>::SetValueByRow(const wxVariant& variant, unsigned int row, unsigned int col);

template <>
unsigned int FlagDataViewModel<Landstalker::RoomClearFlag>::GetColumnCount() const;

template <>
wxString FlagDataViewModel<Landstalker::RoomClearFlag>::GetColumnHeader(unsigned int col) const;

template <>
wxArrayString FlagDataViewModel<Landstalker::RoomClearFlag>::GetColumnChoices(unsigned int col) const;

template <>
wxString FlagDataViewModel<Landstalker::RoomClearFlag>::GetColumnType(unsigned int col) const;

template <>
void FlagDataViewModel<Landstalker::RoomClearFlag>::GetValueByRow(wxVariant& variant, unsigned int row, unsigned int col) const;

template <>
bool FlagDataViewModel<Landstalker::RoomClearFlag>::GetAttrByRow(unsigned int row, unsigned int col, wxDataViewItemAttr& attr) const;

template <>
bool FlagDataViewModel<Landstalker::RoomClearFlag>::SetValueByRow(const wxVariant& variant, unsigned int row, unsigned int col);

template <>
unsigned int FlagDataViewModel<Landstalker::OneTimeEventFlag>::GetColumnCount() const;

template <>
wxString FlagDataViewModel<Landstalker::OneTimeEventFlag>::GetColumnHeader(unsigned int col) const;

template <>
wxArrayString FlagDataViewModel<Landstalker::OneTimeEventFlag>::GetColumnChoices(unsigned int col) const;

template <>
wxString FlagDataViewModel<Landstalker::OneTimeEventFlag>::GetColumnType(unsigned int col) const;

template <>
void FlagDataViewModel<Landstalker::OneTimeEventFlag>::GetValueByRow(wxVariant& variant, unsigned int row, unsigned int col) const;

template <>
bool FlagDataViewModel<Landstalker::OneTimeEventFlag>::GetAttrByRow(unsigned int row, unsigned int col, wxDataViewItemAttr& attr) const;

template <>
bool FlagDataViewModel<Landstalker::OneTimeEventFlag>::SetValueByRow(const wxVariant& variant, unsigned int row, unsigned int col);

template <>
unsigned int FlagDataViewModel<Landstalker::SacredTreeFlag>::GetColumnCount() const;

template <>
wxString FlagDataViewModel<Landstalker::SacredTreeFlag>::GetColumnHeader(unsigned int col) const;

template <>
wxArrayString FlagDataViewModel<Landstalker::SacredTreeFlag>::GetColumnChoices(unsigned int col) const;

template <>
wxString FlagDataViewModel<Landstalker::SacredTreeFlag>::GetColumnType(unsigned int col) const;

template <>
void FlagDataViewModel<Landstalker::SacredTreeFlag>::GetValueByRow(wxVariant& variant, unsigned int row, unsigned int col) const;

template <>
bool FlagDataViewModel<Landstalker::SacredTreeFlag>::GetAttrByRow(unsigned int row, unsigned int col, wxDataViewItemAttr& attr) const;

template <>
bool FlagDataViewModel<Landstalker::SacredTreeFlag>::SetValueByRow(const wxVariant& variant, unsigned int row, unsigned int col);

template <>
unsigned int FlagDataViewModel<Landstalker::WarpList::Transition>::GetColumnCount() const;

template <>
wxString FlagDataViewModel<Landstalker::WarpList::Transition>::GetColumnHeader(unsigned int col) const;

template <>
wxArrayString FlagDataViewModel<Landstalker::WarpList::Transition>::GetColumnChoices(unsigned int col) const;

template <>
wxString FlagDataViewModel<Landstalker::WarpList::Transition>::GetColumnType(unsigned int col) const;

template <>
void FlagDataViewModel<Landstalker::WarpList::Transition>::GetValueByRow(wxVariant& variant, unsigned int row, unsigned int col) const;

template <>
bool FlagDataViewModel<Landstalker::WarpList::Transition>::GetAttrByRow(unsigned int row, unsigned int col, wxDataViewItemAttr& attr) const;

template <>
bool FlagDataViewModel<Landstalker::WarpList::Transition>::SetValueByRow(const wxVariant& variant, unsigned int row, unsigned int col);

template <>
unsigned int FlagDataViewModel<Landstalker::ChestItem>::GetColumnCount() const;

template <>
wxString FlagDataViewModel<Landstalker::ChestItem>::GetColumnHeader(unsigned int col) const;

template <>
wxArrayString FlagDataViewModel<Landstalker::ChestItem>::GetColumnChoices(unsigned int col) const;

template <>
wxString FlagDataViewModel<Landstalker::ChestItem>::GetColumnType(unsigned int col) const;

template <>
void FlagDataViewModel<Landstalker::ChestItem>::GetValueByRow(wxVariant& variant, unsigned int row, unsigned int col) const;

template <>
bool FlagDataViewModel<Landstalker::ChestItem>::GetAttrByRow(unsigned int row, unsigned int col, wxDataViewItemAttr& attr) const;

template <>
bool FlagDataViewModel<Landstalker::ChestItem>::SetValueByRow(const wxVariant& variant, unsigned int row, unsigned int col);

template <>
unsigned int FlagDataViewModel<Landstalker::Character>::GetColumnCount() const;

template <>
wxString FlagDataViewModel<Landstalker::Character>::GetColumnHeader(unsigned int col) const;

template <>
wxArrayString FlagDataViewModel<Landstalker::Character>::GetColumnChoices(unsigned int col) const;

template <>
wxString FlagDataViewModel<Landstalker::Character>::GetColumnType(unsigned int col) const;

template <>
void FlagDataViewModel<Landstalker::Character>::GetValueByRow(wxVariant& variant, unsigned int row, unsigned int col) const;

template <>
bool FlagDataViewModel<Landstalker::Character>::GetAttrByRow(unsigned int row, unsigned int col, wxDataViewItemAttr& attr) const;

template <>
bool FlagDataViewModel<Landstalker::Character>::SetValueByRow(const wxVariant& variant, unsigned int row, unsigned int col);

template <>
unsigned int FlagDataViewModel<Landstalker::TileSwapFlag>::GetColumnCount() const;

template <>
bool FlagDataViewModel<Landstalker::TileSwapFlag>::AddRow(unsigned int row);


template <>
wxString FlagDataViewModel<Landstalker::TileSwapFlag>::GetColumnHeader(unsigned int col) const;

template <>
wxArrayString FlagDataViewModel<Landstalker::TileSwapFlag>::GetColumnChoices(unsigned int col) const;

template <>
wxString FlagDataViewModel<Landstalker::TileSwapFlag>::GetColumnType(unsigned int col) const;

template <>
void FlagDataViewModel<Landstalker::TileSwapFlag>::GetValueByRow(wxVariant& variant, unsigned int row, unsigned int col) const;

template <>
bool FlagDataViewModel<Landstalker::TileSwapFlag>::GetAttrByRow(unsigned int row, unsigned int col, wxDataViewItemAttr& attr) const;

template <>
bool FlagDataViewModel<Landstalker::TileSwapFlag>::SetValueByRow(const wxVariant& variant, unsigned int row, unsigned int col);

template <>
unsigned int FlagDataViewModel<Landstalker::TreeWarpFlag>::GetColumnCount() const;

template <>
bool FlagDataViewModel<Landstalker::TreeWarpFlag>::AddRow(unsigned int row);


template <>
wxString FlagDataViewModel<Landstalker::TreeWarpFlag>::GetColumnHeader(unsigned int col) const;

template <>
wxArrayString FlagDataViewModel<Landstalker::TreeWarpFlag>::GetColumnChoices(unsigned int col) const;

template <>
wxString FlagDataViewModel<Landstalker::TreeWarpFlag>::GetColumnType(unsigned int col) const;

template <>
void FlagDataViewModel<Landstalker::TreeWarpFlag>::GetValueByRow(wxVariant& variant, unsigned int row, unsigned int col) const;

template <>
bool FlagDataViewModel<Landstalker::TreeWarpFlag>::GetAttrByRow(unsigned int row, unsigned int col, wxDataViewItemAttr& attr) const;

template <>
bool FlagDataViewModel<Landstalker::TreeWarpFlag>::SetValueByRow(const wxVariant& variant, unsigned int row, unsigned int col);

#endif // _FLAG_DATA_VIEW_MODEL_H_
