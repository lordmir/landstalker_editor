#include <main/AssemblyAssets.h>
#include <landstalker/main/Rom.h>
#include <landstalker/main/GameData.h>
#include <cstdio>
#include <map>
#include <stdexcept>

#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#elif defined(__APPLE__)
#include <CommonCrypto/CommonDigest.h>
#else
#include <glib.h>
#endif

namespace fs = std::filesystem;

namespace
{
// Original, headerless dumps accepted by the disassembly's extract_assets.py.
const std::map<std::string, std::string> hashes = {
    {"us", "ad9f49cf2d528ee40fab74f8687ed908036873e54a7dd30c5dc32286c29fc614"},
    {"jp", "d0c2080a7890bd908dcb698173266d2326e7bba8f701afba1104c9e67d6c116a"},
    {"eur", "1db4914301afc14beb1f66090cda12be943355d5083d61056492aeb18e8d581f"},
    {"fr", "909f5fd141edbede56e6e54402dc61c0c4320edd75991323a37bc74222234fc8"},
    {"de", "22b4e3dbca86dc179ee279fbcee9ce1569e6e21006815557ffd17a81d80647de"},
    {"beta", "64f4d40a45356107f00ad819e4fde792b1a413c6a22672a57ab8b4caf3c12a56"},
};

std::string Digest(const Landstalker::Rom& rom)
{
    unsigned char bytes[32];
#ifdef _WIN32
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0)
        throw std::runtime_error("Unable to initialise SHA-256.");
    auto status = BCryptHash(algorithm, nullptr, 0, const_cast<PUCHAR>(rom.data()),
                             static_cast<ULONG>(rom.size()), bytes, sizeof(bytes));
    BCryptCloseAlgorithmProvider(algorithm, 0);
    if (status != 0)
        throw std::runtime_error("Unable to verify ROM.");
#elif defined(__APPLE__)
    CC_SHA256(rom.data(), static_cast<CC_LONG>(rom.size()), bytes);
#else
    auto checksum = g_checksum_new(G_CHECKSUM_SHA256);
    g_checksum_update(checksum, rom.data(), rom.size());
    gsize length = sizeof(bytes);
    g_checksum_get_digest(checksum, bytes, &length);
    g_checksum_free(checksum);
#endif
    constexpr char hex[] = "0123456789abcdef";
    std::string result;
    for (auto byte : bytes)
    {
        result += hex[byte >> 4];
        result += hex[byte & 15];
    }
    return result;
}

}

static void ExtractRom(const std::vector<AssemblyAssets::Asset>& missing, const std::string& region,
                       const Landstalker::Rom& rom)
{
    const auto expected = hashes.find(region);
    if (expected == hashes.end() || rom.size() != Landstalker::RomOffsets::EXPECTED_SIZE)
        throw std::runtime_error("Select an original, headerless 2 MiB ROM for this region.");
    if (Digest(rom) != expected->second)
        throw std::runtime_error("The ROM does not match the original release for this region.");

    for (const auto& asset : missing)
    {
        fs::create_directories(asset.path.parent_path());
        // Exclusive creation protects edits even if the file appeared after the scan.
#ifdef _WIN32
        auto output = _wfopen(asset.path.c_str(), L"wbx");
#else
        auto output = std::fopen(asset.path.c_str(), "wbx");
#endif
        if (!output)
            throw std::runtime_error("Cannot create " + asset.path.string());
        auto written = std::fwrite(rom.data(asset.offset), 1, asset.size, output);
        if (std::fclose(output) != 0 || written != asset.size)
        {
            fs::remove(asset.path);
            throw std::runtime_error("Cannot write " + asset.path.string());
        }
    }
}

void AssemblyAssets::Extract(const std::vector<Asset>& missing, const std::string& region, const fs::path& file)
{
    if (fs::file_size(file) != Landstalker::RomOffsets::EXPECTED_SIZE)
        throw std::runtime_error("Select an original, headerless 2 MiB ROM for this region.");
    ExtractRom(missing, region, Landstalker::Rom(file.string()));
}

std::string AssemblyAssets::Region(const Landstalker::Rom& rom)
{
    using R = Landstalker::RomOffsets::Region;
    switch (rom.get_region())
    {
    case R::US: return "US";
    case R::UK: return "EUR";
    case R::JP: return "JP";
    case R::FR: return "FR";
    case R::DE: return "DE";
    case R::US_BETA: return "BETA";
    default: throw std::runtime_error("Unknown ROM region.");
    }
}

void AssemblyAssets::Seed(const Project& build, const Landstalker::GameData& game, const Landstalker::Rom* rom)
{
    const auto project = build.source.parent_path();
    // The editor does not own every INCBIN (e.g. the sine table). Seed the
    // destination before serialising edits, including when retrying a clone.
    const auto missing = FindMissing(build);
    if (rom)
    {
        if (!missing.empty())
            ExtractRom(missing, build.region, *rom);
    }
    else if (!game.GetBasePath().empty())
    {
        for (const auto& asset : missing)
        {
            const auto original = game.GetBasePath() / asset.path.lexically_relative(project);
            if (fs::is_regular_file(original))
            {
                fs::create_directories(asset.path.parent_path());
                fs::copy_file(original, asset.path, fs::copy_options::skip_existing);
            }
        }
    }
}

bool AssemblyAssets::SaveProject(Landstalker::GameData& game, const Project& build)
{
    const auto& source = build.source;
    const auto project = source.parent_path();
    // Read the destination's INCLUDE and INCBIN labels after seeding it.
    // An in-place ASM save already has its paths, including unsaved additions.
    if (game.GetBasePath() != project && fs::exists(project / "metadata/rom_assets.csv"))
    {
        game.GetRoomData()->UseAssemblyPaths(source);
        game.GetGraphicsData()->UseAssemblyPaths(source);
        game.GetSpriteData()->UseAssemblyPaths(source);
        game.GetAudioData()->DataManager::Open(source);
        game.GetStringData()->UseAssemblyPaths(source);
        game.GetScriptData()->UseAssemblyPaths(source);
    }
    return game.Save(project);
}
