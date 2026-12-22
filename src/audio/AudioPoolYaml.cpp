#include <audio/AudioPoolYaml.h>

#include <fstream>
#include <stdexcept>

#include <landstalker/audio/SoundEventYaml.h>
#include <yaml-cpp/yaml.h>

namespace AudioPoolYaml
{
using Landstalker::MusicData;
namespace fs = std::filesystem;

std::vector<std::string> FileNames(const MusicData& data, Kind kind)
{
	const bool music = kind == Kind::Music;
	const auto count = music ? data.GetMusicTrackPool().size() : data.GetSfxPool().size();
	std::vector<std::string> names;
	for (std::size_t i = 0; i < count; ++i)
	{
		names.push_back((music ? data.GetMusicTrackFileName(i) : data.GetSfxFileName(i)) + ".yaml");
	}
	return names;
}

void Export(const MusicData& data, Kind kind, const fs::path& directory)
{
	const auto names = FileNames(data, kind);
	// Finish encoding the entire pool before overwriting any existing files.
	std::vector<std::string> documents;
	for (std::size_t i = 0; i < names.size(); ++i)
	{
		const auto path = directory / names[i];
		if (fs::is_symlink(path) || (fs::exists(path) && !fs::is_regular_file(path)))
			throw std::runtime_error("Cannot replace " + names[i]);
		documents.push_back(kind == Kind::Music
			? Landstalker::MusicTrackToYamlText(data.GetMusicTrackPool()[i])
			: Landstalker::SfxEntryToYamlText(data.GetSfxPool()[i]));
	}
	for (std::size_t i = 0; i < names.size(); ++i)
	{
		std::ofstream file(directory / names[i], std::ios::binary);
		file << documents[i];
		file.close();
		if (!file) throw std::runtime_error("Could not write " + names[i]);
	}
}

void Import(MusicData& data, Kind kind, const fs::path& directory)
{
	const auto names = FileNames(data, kind);
	// Stable filenames identify entries even when the user edits their display names.
	// Read into a separate pool so a bad file cannot leave earlier entries changed.
	std::vector<MusicData::MusicTrackEntry> music;
	std::vector<MusicData::SfxPoolEntry> sfx;
	for (const auto& name : names)
	{
		try
		{
			std::ifstream file(directory / name, std::ios::binary);
			if (!file) throw std::runtime_error("File missing or unreadable");
			const auto root = YAML::Load(file);
			if (!root.IsMap() || !root["channels"].IsMap())
				throw std::runtime_error("Expected a channels map");
			if (kind == Kind::Music)
			{
				if (root["type"]) throw std::runtime_error("Expected music, found SFX");
				music.push_back(Landstalker::MusicTrackEntryFromYaml(root));
			}
			else
			{
				const int type = root["type"].as<int>(0);
				if (type != 1 && type != 2) throw std::runtime_error("Expected SFX type 1 or 2");
				sfx.push_back(Landstalker::SfxPoolEntryFromYaml(root));
			}
		}
		catch (const std::exception& e)
		{
			throw std::runtime_error(name + ": " + e.what());
		}
	}
	if (kind == Kind::Music) data.SetMusicTrackPool(music);
	else data.SetSfxPool(sfx);
}
}
