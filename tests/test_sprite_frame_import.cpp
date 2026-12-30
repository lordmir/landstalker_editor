#include <cstdlib>
#include <landstalker/main/SpriteData.h>
#include <landstalker/main/Rom.h>
#include <sprites/SpriteFrameImport.h>
#include <gtest/gtest.h>
#include <sstream>

using Landstalker::SpriteFrame;

TEST(SpriteFrameImport, BinaryRoundTripAndTruncation)
{
	SpriteFrame source;
	source.SetSubSprites({{-128, -128, 2, 1}, {120, 120, 1, 1}});
	source.GetTileset()->GetTilePixels(0)[3] = 14;
	for (bool compressed : {false, true})
	{
		source.SetCompressed(compressed);
		auto bytes = source.GetBits();
		const auto decoded = SpriteFrameImport::ReadFrame(bytes);
		EXPECT_EQ(source, decoded);
		EXPECT_EQ(compressed, decoded.GetCompressed());
		while (!bytes.empty())
		{
			bytes.pop_back();
			EXPECT_THROW(SpriteFrameImport::ReadFrame(bytes), std::runtime_error);
		}
	}
}

TEST(SpriteFrameImport, MapRequiresValidAlignedPieces)
{
	SpriteFrame source;
	source.SetSubSprites({{0, 0, 1, 1}});
	std::istringstream valid("1\r\n-08, 00,2,1\r\n");
	auto imported = SpriteFrameImport::ReadMap(source, valid);
	EXPECT_EQ(2u, imported.GetTileCount());
	EXPECT_EQ(-8, imported.GetSubSprite(0).x);
	EXPECT_TRUE(imported.GetCompressed());
	for (auto text : {"", "0", "2\n0,0,1,1", "0\n0,0,1", "0\n0,0,1,1,", "0\n120,0,2,1",
	                  "0\n1,0,1,1", "0\n0,0,-1,1", "0\n0,0,4,5", "0\n0,0,1,1\nBAD"})
	{
		std::istringstream bad(text);
		EXPECT_THROW(SpriteFrameImport::ReadMap(source, bad), std::runtime_error);
	}
	EXPECT_EQ(1u, source.GetTileCount());
	EXPECT_FALSE(source.GetCompressed());
}

TEST(SpriteFrameImport, RawTilesMatchCurrentLayout)
{
	SpriteFrame source;
	source.SetSubSprites({{0, 0, 2, 1}});
	std::vector<uint8_t> bytes(64, 0x23);
	auto result = SpriteFrameImport::ReadTiles(source, bytes);
	EXPECT_EQ(bytes, result.GetTileset()->GetBits(false));
	EXPECT_NE(bytes, source.GetTileset()->GetBits(false));
	bytes.pop_back();
	EXPECT_THROW(SpriteFrameImport::ReadTiles(source, bytes), std::runtime_error);
}

TEST(SpriteFrameImport, RomFramesRoundTrip)
{
	const auto path = std::getenv("LANDSTALKER_ROM_PATH");
	if (!path || !*path) GTEST_SKIP() << "Set LANDSTALKER_ROM_PATH to a ROM file";
	const Landstalker::Rom rom(path);
	const Landstalker::SpriteData sprites(rom);
	size_t count = 0;
	for (int id = 0; id < 256; ++id)
	{
		if (!sprites.IsSprite(id)) continue;
		for (const auto& name : sprites.GetSpriteFrames(id))
		{
			SCOPED_TRACE(name);
			const auto frame = sprites.GetSpriteFrame(name)->GetData();
			EXPECT_EQ(*frame, SpriteFrameImport::ReadFrame(frame->GetBits()));
			++count;
		}
	}
	EXPECT_GT(count, 0u);
}
