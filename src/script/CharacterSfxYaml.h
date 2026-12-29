#pragma once

#include <landstalker/main/StringData.h>
#include <yaml-cpp/yaml.h>

#include <array>
#include <stdexcept>

// The ROM uses FF as the terminator. Validate the full replacement before
// writing any sound, retaining the format's zero default for omitted IDs.
inline void ApplyCharacterSfxYaml(const YAML::Node& root, Landstalker::StringData& strings)
{
	if (!root.IsMap() || root.size() != 1 || !root["SpecialCharTalkSfx"].IsMap())
	{
		throw std::runtime_error("Expected a SpecialCharTalkSfx mapping.");
	}
	std::array<int, 256> sounds;
	sounds.fill(-1);
	const auto count = strings.GetSpecialCharNameCount();
	if (count > sounds.size()) throw std::runtime_error("Too many characters for byte-sized IDs.");
	for (const auto& entry : root["SpecialCharTalkSfx"])
	{
		const auto id = entry.first.as<unsigned>();
		const auto sound = entry.second.as<unsigned>();
		if (id >= count || sounds[id] != -1 || sound >= 0xFF)
		{
			throw std::runtime_error("Invalid or duplicate character ID or invalid sound ID.");
		}
		sounds[id] = static_cast<int>(sound);
	}
	for (std::size_t id = 0; id < count; ++id)
	{
		strings.SetCharacterTalkSound(static_cast<uint8_t>(id),
			sounds[id] < 0 ? 0 : static_cast<uint8_t>(sounds[id]));
	}
}
