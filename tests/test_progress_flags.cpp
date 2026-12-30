#include <gtest/gtest.h>
#include <script/ProgressFlagsDataViewModel.h>

#include <cstdlib>
#include <limits>

namespace {
using Landstalker::ProgressFlags;
using Flags = ProgressFlags::Flags;

TEST(ProgressFlags, RejectsInvalidDataBeforeReplacement)
{
	for (const char* yaml : {"", "[]", "{}", "- Quest: 1", "- Quest: 0\n  Flags: []",
		"- {Quest: 8, Flags: [1]}", "- {Quest: -1, Flags: [1]}",
		"- {Quest: 0, Flags: [2048]}", "- {Quest: 0, Flags: [65536]}",
		"- {Quest: 1, Flags: [1]}\n- {Quest: 1, Flags: [2]}",
		"- {Quest: 0, Flags: [1]}\n---\n[]"})
	{
		EXPECT_THROW(ProgressFlags::FromYaml(yaml), std::exception) << yaml;
	}
	EXPECT_THROW(ProgressFlags::MakeAsm({}), std::invalid_argument);
	const Flags oversized{{0, std::vector<uint16_t>(256, 1)}};
	EXPECT_THROW(ProgressFlags::MakeAsm(oversized), std::invalid_argument);
}

TEST(ProgressFlags, SparseQuestsAndTrailingBlanksRoundTrip)
{
	const Flags flags{{1, {0, ProgressFlags::NONE, 2047, ProgressFlags::NONE}}, {7, {ProgressFlags::NONE}}};
	auto table = ProgressFlags::MakeAsm(flags);
	EXPECT_EQ(ProgressFlags::GetFlags(table), flags);
	auto restored = ProgressFlags::FromYaml(ProgressFlags::ToYaml(table));
	EXPECT_EQ(ProgressFlags::GetFlags(restored), flags);
	auto* func = table.GetMapping("GetFlagProgress");
	ASSERT_NE(func, nullptr);
	for (auto& stmt : *func->statements)
	{
		if (auto* mapping = std::get_if<Landstalker::Statements::ProgressFlagMapping>(&stmt))
		{
			mapping->mapping[0] = 12;
			EXPECT_THROW(ProgressFlags::GetFlags(table), std::invalid_argument);
			return;
		}
	}
	FAIL() << "Expected at least one progress mapping";
}

TEST(ProgressFlags, BlankStepsNeverEmitEarlyTerminators)
{
	auto table = ProgressFlags::MakeAsm({{0, {3, ProgressFlags::NONE, 42, ProgressFlags::NONE}}, {2, {9}}});
	auto expected = ProgressFlags::MakeAsm({{0, {3, ProgressFlags::NONE, 42}}, {2, {9}}});
	Landstalker::AsmFile with_blanks, without_blanks;
	ASSERT_TRUE(table.WriteAsm(with_blanks));
	ASSERT_TRUE(expected.WriteAsm(without_blanks));
	const auto assembly = with_blanks.ToAssembly();
	EXPECT_NE(assembly.find("PickValueBasedOnFlags"), std::string::npos);
	EXPECT_EQ(assembly, without_blanks.ToAssembly());
}

TEST(ProgressFlags, UnloadedModelRejectsEdits)
{
	ProgressFlagsDataViewModel model(nullptr);
	EXPECT_FALSE(model.AddQuest());
	EXPECT_FALSE(model.AddRow(0));
	EXPECT_FALSE(model.SetValueByRow(wxVariant(0L), 0, 2));
	EXPECT_EQ(model.GetQuestProgressFromRow(-1), std::make_pair(-1, -1));
}

TEST(ProgressFlags, EditsStayWithinQuestAndByteBounds)
{
	const auto* root = std::getenv("LANDSTALKER_DISASM_PATH");
	if (!root || !*root) GTEST_SKIP() << "Missing disassembly fixture";
	const std::filesystem::path project(root);
	if (std::filesystem::exists(project / "metadata/rom_assets.csv") &&
		!std::filesystem::exists(project / "assets_packed"))
		GTEST_SKIP() << "Disassembly assets have not been extracted";
	auto gd = std::make_shared<Landstalker::GameData>(project / "landstalker_us.asm");
	ASSERT_TRUE(gd->IsReady());
	auto table = gd->GetScriptData()->GetProgressFlagsFuncs();
	ASSERT_TRUE(table);
	const auto original = *table;
	ProgressFlagsDataViewModel model(gd);
	ASSERT_GT(model.GetCount(), 0u);
	const auto count = model.GetCount();
	wxVariant value;
	model.GetValueByRow(value, count, 2);
	EXPECT_FALSE(model.DeleteRow(count));
	EXPECT_FALSE(model.AppendRow(std::numeric_limits<unsigned>::max()));
	EXPECT_FALSE(model.SetValueByRow(wxVariant(2049L), 0, 2));
	EXPECT_FALSE(model.SetValueByRow(wxVariant("flag"), 0, 2));
	EXPECT_EQ(model.GetRowFromQuestProgress(256, 0), -1);
	EXPECT_THROW(model.ImportYaml("- {Quest: 0, Flags: []}"), std::invalid_argument);
	EXPECT_EQ(model.GetCount(), count);
	EXPECT_EQ(*table, original);

	*table = ProgressFlags::MakeAsm({{0, {1}}, {2, std::vector<uint16_t>(255, 3)}});
	model.Initialise();
	EXPECT_FALSE(model.SwapRows(0, 1));
	EXPECT_FALSE(model.AddRow(1));
	EXPECT_FALSE(model.AppendRow(1));
	ASSERT_TRUE(model.AddQuest());
	EXPECT_EQ(model.GetRowFromQuestProgress(1, 0), 1);
	ASSERT_TRUE(model.AppendRow(1));
	ASSERT_TRUE(model.SetValueByRow(wxVariant(4L), 2, 2));
	ASSERT_TRUE(model.SwapRows(1, 2));
	EXPECT_EQ(ProgressFlags::GetFlags(*table).at(1).at(0), 4);
	ASSERT_TRUE(model.DeleteRow(2));
	ASSERT_TRUE(model.DeleteQuest(1));
	ASSERT_TRUE(model.DeleteQuest(1));
	EXPECT_EQ(model.GetCount(), 1u);
	EXPECT_FALSE(model.DeleteQuest(0));
	EXPECT_FALSE(model.DeleteRow(0));
}
}
