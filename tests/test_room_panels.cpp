#include <rooms/gpu/HeightmapEditing.h>
#include <rooms/gpu/RoomMapHistory.h>
#include <rooms/EntityRoomEdits.h>
#include <rooms/RoomRenderAssets.h>
#include <gtest/gtest.h>
#include <rooms/DoorDataViewModel.h>
#include <rooms/FlagDataViewModel.h>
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

TEST(RoomManagers, MissingGraphicsAndAnimationFrameSizes)
{
	const char* path = std::getenv("LANDSTALKER_ROM_PATH");
	if (!path || !*path) GTEST_SKIP() << "No ROM configured";
	auto game = std::make_shared<Landstalker::GameData>(Landstalker::Rom(path));
	auto data = game->GetRoomData();
	auto room = *data->GetRoom(0);
	ASSERT_TRUE(RoomRenderAssets(*data, room).CombinedBlocks());
	auto broken = room;
	broken.tileset = 0xFF;
	EXPECT_FALSE(RoomRenderAssets(*data, broken).CombinedBlocks());
	broken = room;
	broken.room_palette = 0xFF;
	EXPECT_FALSE(RoomRenderAssets(*data, broken).CombinedBlocks());
	broken = room;
	broken.sec_blockset = 0xFE;
	EXPECT_FALSE(RoomRenderAssets(*data, broken).CombinedBlocks());

	auto parent = data->AddTileset("ManagerTestTiles", 16);
	ASSERT_TRUE(parent);
	auto entry = data->AddAnimatedTileset(parent->GetIndex(), "ManagerTestAnim", 0, 8 * 32, 1, 4);
	ASSERT_TRUE(entry);
	EXPECT_EQ(8u, entry->GetData()->GetFrameSizeTiles());
	EXPECT_EQ(32u, entry->GetData()->GetTileCount());
}

TEST(RoomPanels, EntityHistoryOnlyRestoresEditedRoomTables)
{
	const char* path = std::getenv("LANDSTALKER_ROM_PATH");
	if (!path || !*path) GTEST_SKIP() << "No ROM configured";
	Landstalker::GameData game{Landstalker::Rom(path)};
	auto rooms = game.GetRoomData();
	auto strings = game.GetStringData();
	rooms->SetChestsForRoom(1, {4, 9});
	ASSERT_TRUE(strings->SetRoomCharacters(1, {1, 2}));

	EntityRoomEdits edit;
	EXPECT_TRUE(edit.Snapshot(game, 1).Empty());
	edit.chests = EntityRoomEdits::Chests{true, {}};
	const auto undo = edit.Snapshot(game, 1);
	edit.Apply(game, 1);
	EXPECT_TRUE(rooms->GetNoChestFlagForRoom(1));
	EXPECT_TRUE(rooms->GetChestsForRoom(1).empty());
	ASSERT_TRUE(strings->SetRoomCharacters(1, {7}));
	const auto redo = undo.Snapshot(game, 1);
	undo.Apply(game, 1);
	EXPECT_FALSE(rooms->GetNoChestFlagForRoom(1));
	EXPECT_EQ(rooms->GetChestsForRoom(1), (std::vector<uint8_t>{4, 9}));
	EXPECT_EQ(strings->GetRoomCharacters(1), (std::vector<uint16_t>{7}));
	redo.Apply(game, 1);
	EXPECT_TRUE(rooms->GetNoChestFlagForRoom(1));

	EntityRoomEdits mapping;
	mapping.dialogue.emplace();
	const auto restore = mapping.Snapshot(game, 1);
	mapping.Apply(game, 1);
	EXPECT_TRUE(strings->GetRoomCharacters(1).empty());
	restore.Apply(game, 1);
	EXPECT_EQ(strings->GetRoomCharacters(1), (std::vector<uint16_t>{7}));
}

TEST(RoomPanels, PopupEditsStayLocalAndRespectEncodedLimits)
{
	const char* path = std::getenv("LANDSTALKER_ROM_PATH");
	if (!path || !*path) GTEST_SKIP() << "No ROM configured";
	auto game = std::make_shared<Landstalker::GameData>(Landstalker::Rom(path));
	auto rooms = game->GetRoomData();
	Landstalker::Entity chest;
	chest.SetType(0x12);
	game->GetSpriteData()->SetRoomEntities(0, {chest});
	game->GetSpriteData()->SetRoomEntities(1, {});
	rooms->SetChestsForRoom(1, {4, 9});
	rooms->SetNoChestFlagForRoom(0, true);
	ChestFlagViewModel chests(0, game);
	chests.Initialise();
	EXPECT_EQ(0u, chests.GetCount());
	chests.SetChestSetFlag(true);
	ASSERT_EQ(1u, chests.GetCount());
	EXPECT_FALSE(chests.SetValueByRow(wxVariant(64L), 0, 1));
	EXPECT_FALSE(chests.SetValueByRow(wxVariant(1L), 100, 1));
	ASSERT_TRUE(chests.SetValueByRow(wxVariant(63L), 0, 1));
	chests.SetChestSetFlag(false);
	EXPECT_FALSE(chests.HasChanges());
	chests.SetChestSetFlag(true);
	EXPECT_TRUE(rooms->GetNoChestFlagForRoom(0));
	chests.CommitData();
	EXPECT_EQ(rooms->GetChestsForRoom(0), (std::vector<uint8_t>{63}));
	EXPECT_EQ(rooms->GetChestsForRoom(1), (std::vector<uint8_t>{4, 9}));

	rooms->SetNormalTileSwaps(0, {});
	TileSwapFlagViewModel swaps(0, game);
	swaps.Initialise();
	for (unsigned i = 0; i < 31; ++i) ASSERT_TRUE(swaps.AddRow(i));
	EXPECT_FALSE(swaps.AddRow(31));
	EXPECT_FALSE(swaps.SetValueByRow(wxVariant(32L), 0, 0));
	ASSERT_TRUE(swaps.SetValueByRow(wxVariant(false), 0, 1));
	EXPECT_FALSE(swaps.SetValueByRow(wxVariant(2040L), 0, 2));
	EXPECT_TRUE(swaps.SetValueByRow(wxVariant(2039L), 0, 2));
	EXPECT_TRUE(rooms->GetNormalTileSwaps(0).empty());

	rooms->ClearTreeWarp(0);
	TreeWarpFlagViewModel tree(0, game);
	tree.Initialise();
	ASSERT_TRUE(tree.AddRow(0));
	EXPECT_FALSE(tree.AddRow(1));
	EXPECT_TRUE(tree.SetValueByRow(wxVariant(1023L), 0, 2));
	EXPECT_EQ(2046, tree.GetData().front().flag);
	wxVariant index;
	tree.GetValueByRow(index, 0, 2);
	EXPECT_EQ(1023, index.GetLong());
}

TEST(RoomPanels, StructuralUndoPreservesTheOtherGrid)
{
	using Map = Landstalker::Tilemap3D;
	Map original;
	original.Resize(4, 2);
	original.ResizeHeightmap(2, 3);
	original.SetLeft(5);
	original.SetTop(7);
	original.SetBlock(257, 7, Map::Layer::BG);
	original.SetBlock(513, 7, Map::Layer::FG);
	original.SetHeightmapCell({1, 2}, 0x1234);

	Map edited = original;
	edited.InsertTilemapRowAt(1);
	edited.ResizeHeightmap(3, 2);
	edited.SetLeft(9);
	edited.SetTop(12);
	edited.SetHeightmapCell({2, 1}, 0x2701);

	Map restored = edited;
	RoomMapHistory::RestoreHeightmap(restored, original);
	EXPECT_EQ(5, restored.GetWidth());
	EXPECT_EQ(257, restored.GetBlock(9, Map::Layer::BG).value);
	EXPECT_EQ(513, restored.GetBlock(9, Map::Layer::FG).value);
	EXPECT_EQ(0x1234, restored.GetHeightmapCell({1, 2}));
	EXPECT_EQ(5, restored.GetLeft());
	EXPECT_EQ(7, restored.GetTop());
	RoomMapHistory::RestoreTilemap(restored, original);
	EXPECT_EQ(original, restored);

	RoomMapHistory::RestoreTilemap(restored, edited);
	RoomMapHistory::RestoreHeightmap(restored, edited);
	EXPECT_EQ(edited, restored);
	RoomMapHistory::RestoreTilemap(restored, original);
	EXPECT_EQ(0x2701, restored.GetHeightmapCell({2, 1}));
	EXPECT_EQ(9, restored.GetLeft());
	EXPECT_EQ(12, restored.GetTop());
}

TEST(RoomPanels, HeightmapEditsPreserveUnrelatedFields)
{
	using HeightmapEditing::ReplaceFields;
	EXPECT_EQ(0x4322, ReplaceFields(0x4321, 0x0022, 0x00ff));
	EXPECT_EQ(0x2522, ReplaceFields(0x2511, 0x0022, 0x00ff));
	EXPECT_EQ(0x6a11, ReplaceFields(0x2a11, 0x4000, 0x4000));
	EXPECT_EQ(0x5a11, ReplaceFields(0x7a11, 0x0000, 0x2000));
	EXPECT_EQ(0xd311, ReplaceFields(0xdf11, 0x0300, 0x0f00));
}

TEST(RoomPanels, HeightmapFloodFillUsesWholeCellsAndFourNeighbours)
{
	using HeightmapEditing::FloodFillCells;
	Landstalker::Tilemap3D map;
	EXPECT_TRUE(FloodFillCells(map, 0, 0, 1).empty());
	map.ResizeHeightmap(4, 2);
	for (int i = 0; i < 4; ++i) map.SetHeightmapCell({i, 0}, 0x4123);
	map.SetHeightmapCell({0, 1}, 0x4123);
	map.SetHeightmapCell({1, 1}, 0x4124);
	map.SetHeightmapCell({2, 1}, 0x4223);
	map.SetHeightmapCell({3, 1}, 0x6123);
	EXPECT_EQ(5u, FloodFillCells(map, 0, 1, 0).size());
	EXPECT_TRUE(FloodFillCells(map, 0, 1, 0x4123).empty());
	EXPECT_TRUE(FloodFillCells(map, -1, 0, 0).empty());
	EXPECT_TRUE(FloodFillCells(map, 4, 0, 0).empty());
	map.SetHeightmapCell({0, 0}, 0);
	EXPECT_EQ(1u, FloodFillCells(map, 0, 1, 0).size());
}
