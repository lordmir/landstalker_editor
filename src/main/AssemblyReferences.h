#ifndef _ASSEMBLY_REFERENCES_H_
#define _ASSEMBLY_REFERENCES_H_

#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace AssemblyAssets
{
using Defines = std::map<std::string, std::string>;

struct Project
{
    std::filesystem::path source;
    std::string region;
    Defines defines;
};

struct Asset
{
    std::filesystem::path path;
    std::size_t offset;
    std::size_t size;
};

std::vector<Asset> FindMissing(const Project& project);
}

#endif // _ASSEMBLY_REFERENCES_H_
