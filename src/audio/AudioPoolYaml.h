#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace Landstalker { class MusicData; }

namespace AudioPoolYaml
{
enum class Kind { Music, Sfx };

std::vector<std::string> FileNames(const Landstalker::MusicData& data, Kind kind);
void Export(const Landstalker::MusicData& data, Kind kind, const std::filesystem::path& directory);
void Import(Landstalker::MusicData& data, Kind kind, const std::filesystem::path& directory);
}
