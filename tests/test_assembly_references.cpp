#include <gtest/gtest.h>
#include <main/AssemblyReferences.h>

#include <fstream>
#include <random>

namespace
{
namespace fs = std::filesystem;

class AssemblyReferences : public testing::Test
{
protected:
    const fs::path root = fs::temp_directory_path() / ("assembly-assets-" + std::to_string(std::random_device{}()));
    AssemblyAssets::Project project{root / "game.asm", "us", {{"REGION_CHECK", "1"}, {"REGION", "0"}}};

    void SetUp() override
    {
        ASSERT_TRUE(fs::create_directory(root));
        fs::create_directory(root / "metadata");
        fs::create_directory(root / "code");
        std::ofstream(root / "metadata/rom_assets.csv")
            << "path,size,us,jp\nfont.bin,12,1A,\nother.bin,3,20,22\njp.bin,1,,30\n";
    }

    void TearDown() override
    {
        fs::remove_all(root);
    }
};

TEST_F(AssemblyReferences, OnlyReachableIncbinFilesAreEligible)
{
    std::ofstream(project.source) << R"(
        ; incbin "assets_packed/other.bin"
        dc.b 'incbin "assets_packed/other.bin"'
        incbin "assets_packed/jp.bin"
        incbin "assets_packed/custom.bin"
        incbin "cube.bin"
        Data: INCLUDE "code\nested.asm"
    )";
    std::ofstream(root / "other.asm") << "incbin \"assets_packed/other.bin\"\n";
    std::ofstream(root / "code/nested.asm") << R"(
        Font: IncBin "assets_packed/font.bin" ; incbin "assets_packed/other.bin"
        incbin "assets_packed\font.bin"
    )";
    auto missing = AssemblyAssets::FindMissing(project);
    ASSERT_EQ(missing.size(), 1u);
    EXPECT_EQ(missing.front().path, root / "assets_packed/font.bin");
    EXPECT_EQ(missing.front().offset, 0x1Au);
    EXPECT_EQ(missing.front().size, 12u);
    std::ofstream(project.source) << "; include removed\n";
    EXPECT_TRUE(AssemblyAssets::FindMissing(project).empty());
}

TEST_F(AssemblyReferences, FollowsActiveNestedBuildSwitches)
{
    std::ofstream(project.source) << R"(
        JP: equ 1
        if REGION=JP
            include "does-not-exist.asm"
        elseif REGION_CHECK
            include "code/font.asm"
        else
            incbin "assets_packed/other.bin"
        endif
    )";
    std::ofstream(root / "code/font.asm") << R"(
        if ~def(DISABLE_FONT)
            incbin "assets_packed/font.bin"
        endif
    )";
    auto missing = AssemblyAssets::FindMissing(project);
    ASSERT_EQ(missing.size(), 1u);
    EXPECT_EQ(missing.front().path.filename(), "font.bin");
    project.defines["DISABLE_FONT"] = "1";
    EXPECT_TRUE(AssemblyAssets::FindMissing(project).empty());
    project.defines["REGION_CHECK"] = "0";
    missing = AssemblyAssets::FindMissing(project);
    ASSERT_EQ(missing.size(), 1u);
    EXPECT_EQ(missing.front().path.filename(), "other.bin");
}

TEST_F(AssemblyReferences, SkipsUnknownBranchesMacrosAndExistingEdits)
{
    std::ofstream(project.source) << R"(
        if UNRESOLVED
            incbin "assets_packed/font.bin"
        else
            incbin "assets_packed/other.bin"
        endif
        Optional macro
            incbin "assets_packed/font.bin"
        endm
        incbin "assets_packed/other.bin"
    )";
    fs::create_directory(root / "assets_packed");
    std::ofstream(root / "assets_packed/other.bin") << "local edit";
    EXPECT_TRUE(AssemblyAssets::FindMissing(project).empty());
}

TEST_F(AssemblyReferences, DetectsRecursiveIncludesBeforeRecovery)
{
    std::ofstream(project.source) << "include \"game.asm\"\n";
    EXPECT_THROW(AssemblyAssets::FindMissing(project), std::runtime_error);
    EXPECT_FALSE(fs::exists(root / "assets_packed"));
}
}
