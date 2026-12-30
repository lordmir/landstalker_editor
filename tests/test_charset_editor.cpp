#include <gtest/gtest.h>
#include <landstalker/text/Charset.h>
#include <cstdlib>

namespace {
using namespace Landstalker;
using Region = RomOffsets::Region;

TEST(CharsetEditor, InvalidImportsLeaveAllMappingsIntact)
{
	const auto original = Charset::GetDefaultCharsets(Region::US);
	for (const char* yaml : {
		"Main: {256: X}", "Menu: {-1: X}", "Intro: {0: ''}", "Main: {1: A, 1: B}",
		"Credits: []", "Main: {0: X}\nConstants: {TEST: 256}", "Constants: {BAD-NAME: 1}",
		"Constants: {NAME: 1, CHR_NAME: 2}", "Diacritics: {a: {b: ''}}", "Diacritics: {a: []}",
		"ControlChars: {STRING_BEGIN: 99999999999999999999999999}",
		"ControlChars: {STRING_BEGIN: 12}\nConstants: {STR_BEGIN: 13}", "Unexpected: {}",
		"Diacritics: {a: {b: x, b: y}}", "ControlChars: {NEWLINE: 256}"})
	{
		auto edited = original;
		EXPECT_FALSE(Charset::LoadCharsetsFromYamlText(yaml, edited)) << yaml;
		EXPECT_EQ(edited, original) << yaml;
	}
}

TEST(CharsetEditor, MarkerAndControlOverridesRoundTrip)
{
	auto edited = Charset::GetDefaultCharsets(Region::US);
	edited.control_chars["PAUSE_1S_NO_SKIP"] = L"custom";
	Charset::SetStringBegin(edited, 90);
	EXPECT_EQ(edited.control_chars.at("STRING_BEGIN"), L"90");
	EXPECT_EQ(edited.control_chars.at("NEWLINE"), L"93");
	EXPECT_EQ(edited.control_chars.at("PAUSE_1S_NO_SKIP"), L"custom");
	auto restored = Charset::GetDefaultCharsets(Region::US);
	restored.control_chars["NEWLINE"] = L"custom";
	ASSERT_TRUE(Charset::LoadCharsetsFromYamlText(Charset::CharsetsToYamlText(edited), restored));
	EXPECT_EQ(restored, edited);
	ASSERT_TRUE(Charset::LoadCharsetsFromYamlText("Constants: {STR_BEGIN: 85}", restored));
	EXPECT_EQ(restored.eos_marker, 85);
	EXPECT_EQ(restored.control_chars.at("NEWLINE"), L"88");
	EXPECT_EQ(restored.control_chars.at("PAUSE_1S_NO_SKIP"), L"custom");
}

TEST(CharsetEditor, ClearingAllDiacriticsSurvivesReload)
{
	auto original = Charset::GetDefaultCharsets(Region::JP);
	ASSERT_FALSE(original.diacritics.empty());
	auto edited = original;
	edited.diacritics.clear();
	ASSERT_TRUE(Charset::LoadCharsetsFromYamlText(Charset::CharsetsToYamlText(edited), original));
	EXPECT_EQ(original, edited);
}

TEST(CharsetEditor, EmptyMappingsCannotStallEncoding)
{
	LSString text(L"A", {{0, L""}, {1, L"A"}}, {{L"^", {{L"a", L""}}}});
	EXPECT_EQ(text.Str(), L"A");
	uint8_t bytes[8]{};
	ASSERT_EQ(text.Encode(bytes, sizeof(bytes)), 2u);
	EXPECT_EQ(bytes[1], 1);
	LSString invalid(L"{zz}", {}, {});
	EXPECT_THROW(invalid.Encode(bytes, sizeof(bytes)), std::runtime_error);
}

TEST(CharsetEditor, RegionalMetadataRoundTrips)
{
	const auto root = std::getenv("LANDSTALKER_DISASM_PATH");
	if (!root) GTEST_SKIP() << "No assembly fixture";
	for (auto region : {Region::US, Region::FR, Region::DE, Region::JP})
	{
		const auto path = std::filesystem::path(root) / "metadata" /
			("charset_" + Charset::GetCharsetYamlName(region) + ".yaml");
		auto loaded = Charset::GetDefaultCharsets(region);
		ASSERT_TRUE(Charset::LoadCharsetsFromYaml(path, loaded)) << path;
		auto restored = Charset::GetDefaultCharsets(region);
		ASSERT_TRUE(Charset::LoadCharsetsFromYamlText(Charset::CharsetsToYamlText(loaded), restored));
		EXPECT_EQ(restored, loaded) << path;
	}
}
}
