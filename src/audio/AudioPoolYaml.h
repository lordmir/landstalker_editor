#ifndef _AUDIO_POOL_YAML_H_
#define _AUDIO_POOL_YAML_H_

#include <audio/AudioSequenceKind.h>

#include <filesystem>
#include <string>
#include <vector>

namespace Landstalker { class MusicData; }

namespace AudioPoolYaml
{
using Kind = AudioSequenceKind;

std::vector<std::string> FileNames(const Landstalker::MusicData& data, Kind kind);
void Export(const Landstalker::MusicData& data, Kind kind, const std::filesystem::path& directory);
void Import(Landstalker::MusicData& data, Kind kind, const std::filesystem::path& directory);
}

#endif // _AUDIO_POOL_YAML_H_
