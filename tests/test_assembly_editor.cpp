#include <gtest/gtest.h>
#include <script/CutsceneAsmSugar.h>
#include <script/AsmSymbolHarvester.h>

TEST(AssemblyEditor, RejectsPartialAndOutOfRangeImmediates)
{
	for (const std::string line : {"<Playback 12A>", "<Playback $100>", "<Playback 5, 1>",
		"<PlayCutscene $10000>", "<PlayCutsceneAndWait 1, 65536>", "<Playback 4294967296>"})
	{
		EXPECT_FALSE(CutsceneSugar::ParseToken(line)) << line;
		EXPECT_EQ(CutsceneSugar::ToAsm(line), line);
	}
	EXPECT_TRUE(CutsceneSugar::ParseToken("<Playback $FF>"));
	EXPECT_TRUE(CutsceneSugar::ParseToken("<PlayCutsceneAndWait $FFFF, 65535>"));
}

TEST(AssemblyEditor, PreservesUnrecognisedSourceAndBranchComments)
{
	for (const std::string code : {"move.b #12F,d0\nbsr.w PlaybackInput\n",
		"move.b #$100,d0\nbsr.w PlaybackInput\n", "move.b #1,d0\nbsr.s PlaybackInput\n",
		"move.b #1,d0\nbsr.w PlaybackInput ; authored\n",
		"move.w #1,d0\nmove.w #2,d1 ; delay\nbsr.w ShowCutsceneDialogueAndWait\n"})
	{
		EXPECT_EQ(CutsceneSugar::ToSugar(code), code);
	}
	const std::string long_line = "<Playback " + std::string(100000, '1') + ">";
	EXPECT_FALSE(CutsceneSugar::ParseToken(long_line));
}

TEST(AssemblyEditor, ExpandsCallsAndKeepsDisplayNamesOnOneLine)
{
	const auto code = CutsceneSugar::ToAsm("<Playback 12>\n", [](const auto&) { return "one\r\ntwo"; });
	EXPECT_EQ(code, "\t\tmove.b\t#$0C,d0\t  ; one  two\n\t\tbsr.w\tPlaybackInput\n");
	EXPECT_EQ(CutsceneSugar::ToSugar(code), "\t\t<Playback $00C>\n");
}

TEST(AssemblyEditor, MissingSymbolFileCanBePrewarmedRepeatedly)
{
	const auto path = std::filesystem::path(__FILE__).parent_path() / "absent.asm";
	AsmSymbolHarvester::Prewarm(path, {});
	AsmSymbolHarvester::Prewarm(path, {});
	const auto& symbols = AsmSymbolHarvester::Get(path, {});
	EXPECT_TRUE(symbols.constants.empty());
	EXPECT_EQ(&symbols, &AsmSymbolHarvester::Get(path, {}));
}
