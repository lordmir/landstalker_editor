#ifndef _ASSEMBLY_ASSETS_H_
#define _ASSEMBLY_ASSETS_H_

#include <main/AssemblyReferences.h>
#include <string>
#include <vector>

namespace Landstalker { class Rom; class GameData; }

namespace AssemblyAssets
{
std::string Region(const Landstalker::Rom& rom);
bool SaveProject(Landstalker::GameData& game, const Project& project);

void Seed(const Project& project, const Landstalker::GameData& game, const Landstalker::Rom* rom);
void Extract(const std::vector<Asset>& missing, const std::string& region, const std::filesystem::path& rom);
}

#endif // _ASSEMBLY_ASSETS_H_
