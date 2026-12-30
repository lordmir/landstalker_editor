#pragma once

#include <landstalker/main/GameData.h>
#include <optional>

// Only include tables changed by this edit. Undoing a position change must
// leave changes made separately in the room's Chest or Dialogue editor alone.
struct EntityRoomEdits
{
    struct Chests
    {
        bool shared;
        std::vector<uint8_t> items;
    };
    std::optional<Chests> chests;
    std::optional<std::vector<Landstalker::Character>> dialogue;

    bool Empty() const { return !chests && !dialogue; }

    EntityRoomEdits Snapshot(const Landstalker::GameData& game, uint16_t room) const
    {
        EntityRoomEdits result;
        if (chests)
        {
            const auto data = game.GetRoomData();
            result.chests = Chests{data->GetNoChestFlagForRoom(room), data->GetChestsForRoom(room)};
        }
        if (dialogue)
        {
            result.dialogue = game.GetStringData()->GetRoomCharacters(room);
        }
        return result;
    }

    void Apply(Landstalker::GameData& game, uint16_t room) const
    {
        if (chests)
        {
            const auto data = game.GetRoomData();
            data->SetNoChestFlagForRoom(room, chests->shared);
            if (!chests->shared)
            {
                data->SetChestsForRoom(room, chests->items);
            }
        }
        if (dialogue)
        {
            game.GetStringData()->SetRoomCharacters(room, *dialogue);
        }
    }
};
