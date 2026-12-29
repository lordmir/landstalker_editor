#include <gtest/gtest.h>
#include <rooms/DoorDataViewModel.h>
#include <rooms/TileSwapDataViewModel.h>

#include <cstdlib>

TEST(RoomPanels, DoorAndSwapEditsStayLocalUntilCommit)
{
	const char* path = std::getenv("LANDSTALKER_ROM_PATH");
	if (!path || !*path) GTEST_SKIP() << "No ROM configured";
	auto game = std::make_shared<Landstalker::GameData>(Landstalker::Rom(path));
	auto rooms = game->GetRoomData();
	rooms->SetDoors(0, {Landstalker::Door(), Landstalker::Door()});
	rooms->SetTileSwaps(0, {});

	DoorDataViewModel doors(0, game);
	EXPECT_FALSE(doors.SetValueByRow(wxVariant(4L), 0, 3));
	EXPECT_FALSE(doors.HasChanges());
	ASSERT_TRUE(doors.DeleteRow(0));
	EXPECT_EQ(1u, doors.GetCount());
	EXPECT_TRUE(doors.HasChanges());
	EXPECT_FALSE(doors.DeleteRow(1));
	EXPECT_EQ(2u, rooms->GetDoors(0).size());

	TileSwapDataViewModel swaps(0, game);
	EXPECT_EQ("bool", swaps.GetColumnType(1));
	ASSERT_TRUE(swaps.AddRow(0));
	ASSERT_TRUE(swaps.AddRow(1));
	swaps.CommitData();
	ASSERT_FALSE(swaps.HasChanges());
	ASSERT_TRUE(swaps.SetValueByRow(wxVariant(true), 0, 1));
	EXPECT_TRUE(swaps.HasChanges());
	EXPECT_FALSE(rooms->GetTileSwaps(0).at(0).active);
	ASSERT_TRUE(swaps.SetValueByRow(wxVariant(-1L), 0, 3));
	ASSERT_TRUE(swaps.SetValueByRow(wxVariant(256L), 0, 7));
	ASSERT_TRUE(swaps.SwapRows(0, 1));
	EXPECT_EQ(0, rooms->GetTileSwaps(0).at(0).trigger);
	EXPECT_TRUE(swaps.HasChanges());
	swaps.CommitData();
	const auto saved = rooms->GetTileSwaps(0);
	ASSERT_EQ(2u, saved.size());
	EXPECT_TRUE(saved[1].active);
	EXPECT_EQ(0, saved[1].trigger);
	EXPECT_EQ(0, saved[1].map.src_x);
	EXPECT_EQ(64, saved[1].map.width);
	EXPECT_FALSE(swaps.HasChanges());
}
