#include <gtest/gtest.h>
#include <text/StringDataViewModel.h>
#include <text/StringTableIO.h>
#include <landstalker/main/Rom.h>
#include <cstdlib>
#include <sstream>

namespace
{
using namespace Landstalker;
using Type = StringData::Type;

class StringEditorTest : public testing::Test
{
protected:
    void SetUp() override
    {
        const auto path = std::getenv("LANDSTALKER_ROM_PATH");
        if (!path || !*path) GTEST_SKIP() << "Set LANDSTALKER_ROM_PATH to a ROM file";
        data = std::make_shared<StringData>(Rom(path));
    }

    std::string Write(Type type)
    {
        std::ostringstream out;
        StringTableIO::Write(out, *data, type);
        return out.str();
    }

    void Read(Type type, const std::string& text)
    {
        std::istringstream input(text);
        StringTableIO::Read(input, *data, type);
    }

    std::shared_ptr<StringData> data;
};

TEST_F(StringEditorTest, RoundTripsEveryTable)
{
    for (auto type : {Type::MAIN, Type::INTRO, Type::NAMES, Type::SPECIAL_NAMES, Type::DEFAULT_NAME,
                      Type::ITEM_NAMES, Type::MENU, Type::END_CREDITS, Type::SYSTEM})
    {
        SCOPED_TRACE(static_cast<int>(type));
        const auto original = Write(type);
        Read(type, original);
        EXPECT_EQ(original, Write(type));
    }
}

TEST_F(StringEditorTest, PreservesEmptyRowsAndUntouchedSuffix)
{
    const auto suffix = data->GetString(Type::MAIN, 3);
    Read(Type::MAIN, "\xef\xbb\xbf" "A\r\n\r\nB");
    EXPECT_EQ(L"A", data->GetString(Type::MAIN, 0));
    EXPECT_EQ(L"", data->GetString(Type::MAIN, 1));
    EXPECT_EQ(L"B", data->GetString(Type::MAIN, 2));
    EXPECT_EQ(suffix, data->GetString(Type::MAIN, 3));
}

TEST_F(StringEditorTest, RejectsBadFilesBeforeApplyingRows)
{
    const auto name = Write(Type::DEFAULT_NAME);
    EXPECT_THROW(Read(Type::DEFAULT_NAME, "One\nTwo\n"), std::runtime_error);
    EXPECT_EQ(name, Write(Type::DEFAULT_NAME));
    const auto original = Write(Type::INTRO);
    const auto header = original.substr(0, original.find('\n') + 1);
    const auto start = header + "0\t0\t0\t0\t0\tTEST\t\n";
    for (const auto* bad : {"-1\t0\t0\t0\t0\tA\tB", "65536\t0\t0\t0\t0\tA\tB", "0\t0", "\xff", "\xe2\x82"})
    {
        EXPECT_THROW(Read(Type::INTRO, start + bad), std::exception);
        EXPECT_EQ(original, Write(Type::INTRO));
    }
}

TEST_F(StringEditorTest, EmptyTablesAndModelBounds)
{
    StringDataViewModel names(Type::DEFAULT_NAME, data);
    EXPECT_FALSE(names.AddRow(0));
    EXPECT_FALSE(names.DeleteRow(0));
    StringDataViewModel intro(Type::INTRO, data);
    EXPECT_FALSE(intro.SetValueByRow(wxVariant(-1L), 0, 1));
    EXPECT_TRUE(intro.SetValueByRow(wxVariant(65535L), 0, 1));
    EXPECT_EQ(65535, data->GetIntroString(0).GetDisplayTime());
    EXPECT_FALSE(intro.SetValueByRow(wxVariant(1L), 0, 8));
    while (intro.GetRowCount()) ASSERT_TRUE(intro.DeleteRow(intro.GetRowCount() - 1));
    EXPECT_FALSE(intro.SetValueByRow(wxVariant(1L), 0, 1));
    EXPECT_FALSE(Write(Type::INTRO).empty());
    StringDataViewModel credits(Type::END_CREDITS, data);
    while (credits.GetRowCount()) ASSERT_TRUE(credits.DeleteRow(credits.GetRowCount() - 1));
    EXPECT_EQ("Height\tColumn\tString\n", Write(Type::END_CREDITS));
    ASSERT_TRUE(credits.AddRow(0));
    EXPECT_LT(data->GetEndCreditString(0).GetColumn(), 0);
    EXPECT_FALSE(credits.SetValueByRow(wxVariant(-1L), 0, 2));
    EXPECT_FALSE(credits.SetValueByRow(wxVariant(0L), 0, 1));
    EXPECT_THROW(Read(Type::END_CREDITS, "Height\tColumn\tString\n-1\t1\t\n"), std::runtime_error);
    ASSERT_TRUE(credits.SetValueByRow(wxVariant(-128L), 0, 1));
    EXPECT_EQ(-128, data->GetEndCreditString(0).GetColumn());
}
}
