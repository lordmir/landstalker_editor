#pragma once

#include <landstalker/main/RoomData.h>

// The normal room getters assume all references resolve. Manager dialogs also
// need to display rooms whose imported graphics references are incomplete.
struct RoomRenderAssets
{
	std::shared_ptr<Landstalker::TilesetEntry> tileset;
	std::shared_ptr<Landstalker::PaletteEntry> palette;
	std::shared_ptr<Landstalker::BlocksetEntry> base;
	std::shared_ptr<Landstalker::BlocksetEntry> alternate;

	explicit RoomRenderAssets(const Landstalker::RoomData& data, const Landstalker::Room& room)
	{
		for (const auto& entry : data.GetTilesets())
		{
			if (entry && entry->GetIndex() == room.tileset)
			{
				tileset = entry;
				break;
			}
		}
		const auto& palettes = data.GetRoomPalettes();
		if (room.room_palette < palettes.size())
		{
			palette = palettes[room.room_palette];
		}
		base = data.GetBlockset(room.tileset, room.pri_blockset, 0);
		alternate = data.GetBlockset(room.tileset, room.pri_blockset, room.sec_blockset + 1);
	}

	std::shared_ptr<Landstalker::Blockset> CombinedBlocks() const
	{
		if (!tileset || !tileset->GetData() || !tileset->GetData()->GetTileCount() ||
			!palette || !palette->GetData() ||
			!base || !base->GetData() || !alternate || !alternate->GetData())
		{
			return nullptr;
		}
		auto blocks = std::make_shared<Landstalker::Blockset>(*base->GetData());
		const auto& extra = *alternate->GetData();
		blocks->insert(blocks->end(), extra.begin(), extra.end());
		return blocks->empty() ? nullptr : blocks;
	}
};
