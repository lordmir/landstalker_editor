#include <gtest/gtest.h>

#include <behaviours/BehaviourCommandDataViewRenderer.h>
#include <behaviours/BehaviourScriptDataViewModel.h>

namespace
{
using namespace Landstalker;

wxVariant JumpTo(int target)
{
	auto jump = BehaviourCommand::MakeDefault(Behaviours::CommandType::GOTO_INSTRUCTION);
	std::get<1>(jump.params.at(0)) = target;
	return wxVariant(wxString::FromUTF8(BehaviourCommand::Serialise(jump)));
}

// Read through the same cached value that the view receives.
int Target(const BehaviourScriptDataViewModel& model, unsigned row)
{
	wxVariant value;
	model.GetValueByRow(value, row, 1);
	auto command = BehaviourCommand::Deserialise(value.GetString().ToStdString(wxConvUTF8));
	if (!command || command->command != Behaviours::CommandType::GOTO_INSTRUCTION) return -1;
	return std::get<int>(std::get<1>(command->params.at(0)));
}

TEST(BehaviourEditor, BranchesFollowMovedInstructions)
{
	BehaviourScriptDataViewModel model(nullptr, 0);
	for (unsigned row = 0; row < 3; ++row) ASSERT_TRUE(model.AddRow(row));
	ASSERT_TRUE(model.SetValueByRow(JumpTo(3), 0, 1));
	ASSERT_TRUE(model.SetValueByRow(JumpTo(1), 2, 1));
	EXPECT_EQ(Target(model, 0), 3);
	ASSERT_TRUE(model.AddRow(1));
	EXPECT_EQ(Target(model, 0), 4);
	EXPECT_EQ(Target(model, 3), 1);
	ASSERT_TRUE(model.SwapRows(0, 3));
	EXPECT_EQ(Target(model, 0), 4);
	EXPECT_EQ(Target(model, 3), 1);
	ASSERT_TRUE(model.DeleteRow(2));
	EXPECT_EQ(Target(model, 0), 3);
	EXPECT_EQ(Target(model, 2), 1);
}

TEST(BehaviourEditor, DeletedDestinationRequiresExplicitRepair)
{
	BehaviourScriptDataViewModel model(nullptr, 0);
	for (unsigned row = 0; row < 3; ++row) ASSERT_TRUE(model.AddRow(row));
	ASSERT_TRUE(model.SetValueByRow(JumpTo(2), 0, 1));
	ASSERT_TRUE(model.DeleteRow(1));
	EXPECT_EQ(Target(model, 0), 3);
	EXPECT_FALSE(model.GetProblem().empty());
	ASSERT_TRUE(model.AddRow(2));
	EXPECT_EQ(Target(model, 0), 4);
	ASSERT_TRUE(model.SetValueByRow(JumpTo(2), 0, 1));
	EXPECT_TRUE(model.GetProblem().empty());
	EXPECT_EQ(Target(model, 0), 2);
	EXPECT_FALSE(model.DeleteRow(3));
	EXPECT_FALSE(model.SwapRows(1, 3));
	EXPECT_FALSE(model.AddRow(4));
}
}
