#include <audio/CubePreview.h>

#include <algorithm>
#include <bitset>
#include <stdexcept>
#include <vector>

#include <landstalker/audio/AudioTablesYaml.h>
#include <landstalker/audio/InstrumentParamsYaml.h>
#include <landstalker/audio/SoundEventYaml.h>
#include <landstalker/audio/YmInstrumentYaml.h>
#include <landstalker/main/GameData.h>
#include <yaml-cpp/yaml.h>

namespace CubePreview
{
static void LoadInstruments(CubeDriver* cube, const Landstalker::MusicData& music,
	Landstalker::MusicData::InstrumentParams tables)
{
	YAML::Emitter patches, params;
	Landstalker::EmitYmInstrumentsYaml(patches, music.GetYmInstruments());
	// Cube validates the field widths. Keep reserved bits in the project only.
	for (auto& level : tables.ym_levels) level &= 0x7F;
	for (auto& mask : tables.slots_per_algo) mask &= 0x0F;
	// liblandstalker emits "hold" for 81h. Cube calls it "end" and
	// supplies it implicitly when the list ends without a loop.
	for (auto& effect : tables.pitch_effects)
	{
		effect.erase(std::find(effect.begin(), effect.end(), 0x81), effect.end());
	}
	for (auto& steps : tables.psg_envelopes)
	{
		if (steps.empty()) steps = {0x80, 0x80};
	}
	Landstalker::EmitInstrumentParamsYaml(params, tables);
	if (Cube_LoadInstruments(cube, patches.c_str(), patches.size(), params.c_str(), params.size()) != CUBE_OK)
		throw std::runtime_error("Cube could not load the instrument tables.");
}

static Driver PlayTestNote(const Landstalker::MusicData& music,
	Landstalker::MusicData::InstrumentParams tables, const std::string& track)
{
	Driver driver(Cube_Create(RATE), Cube_Destroy);
	if (!driver) throw std::runtime_error("Could not initialise the Cube driver.");
	auto* cube = driver.get();
	LoadInstruments(cube, music, std::move(tables));

	CubeTrackInfo info{};
	if (Cube_LoadTrack(cube, CUBE_PLAY_FIRST_TRACK, track.data(), track.size(), &info) != CUBE_OK ||
		Cube_Command(cube, CUBE_PLAY_FIRST_TRACK, 0) != CUBE_OK)
		throw std::runtime_error("Cube could not start the instrument preview.");
	return driver;
}

Driver PrepareInstrument(const Landstalker::MusicData& music, std::size_t index)
{
	if (index >= music.GetYmInstruments().size()) throw std::out_of_range("Invalid YM instrument.");
	// Keep the channel alive briefly after key-off so the release is audible.
	const auto track = "tempo: 186\nchannels: {fm1: [{cmd: instrument, id: " + std::to_string(index) +
		"}, {cmd: volume, volume: 15}, {note: C4, length: 48}, {rest: true, length: 24}]}";
	return PlayTestNote(music, music.GetInstrumentParams(), track);
}

Driver PrepareParameter(const Landstalker::MusicData& music, Parameter parameter, std::size_t index)
{
	auto tables = music.GetInstrumentParams();
	const bool envelope = parameter == Parameter::Envelope;
	auto& entries = envelope ? tables.psg_envelopes : tables.pitch_effects;
	if (index >= entries.size()) throw std::out_of_range("Invalid parameter index.");
	if (entries[index].empty()) throw std::invalid_argument("Add a step before testing this entry.");

	// Isolate the selected parameter from the other table, including slot zero.
	const auto env = envelope ? index : 0;
	const auto effect = envelope ? 0 : index;
	if (envelope)
	{
		tables.pitch_effects[0] = {0x81};
		// Cube scans for a sustain marker with an 8-bit cursor at key-off.
		// End incomplete phases here instead of reading the next envelope.
		auto& steps = tables.psg_envelopes[env];
		const auto marker = [](uint8_t step) { return (step & 0x80) != 0; };
		if (steps.size() > 256) throw std::invalid_argument("PSG envelopes support up to 256 steps.");
		if (std::none_of(steps.begin(), steps.end(), marker)) steps.back() |= 0x80;
		if (std::count_if(steps.begin(), steps.end(), marker) == 1)
		{
			if (steps.size() == 256) throw std::invalid_argument("The envelope needs a release end marker.");
			steps.push_back(0x80);
		}
	}
	else
	{
		tables.psg_envelopes[0] = {0x8F, 0x80};
	}
	// Vibrato uses the upper nibble for the effect and the lower for delay.
	const auto track = "tempo: 186\nchannels: {psg1: [{cmd: volume, volume: 15, envelope: " +
		std::to_string(env) + "}, {cmd: vibrato, id: " + std::to_string(effect << 4) +
		"}, {cmd: key_off, release: 24}, {note: C4, length: 72}]}";
	return PlayTestNote(music, std::move(tables), track);
}

Driver PrepareSample(const Landstalker::MusicData& music, std::span<const uint8_t> pcm, uint8_t delay)
{
	if (pcm.empty() || pcm.size() > UINT16_MAX) throw std::runtime_error("Invalid sample length.");
	Driver driver(Cube_Create(RATE), Cube_Destroy);
	if (!driver) throw std::runtime_error("Could not initialise the Cube driver.");
	auto* cube = driver.get();
	LoadInstruments(cube, music, music.GetInstrumentParams());

	// Give the selected slice its own directory so unrelated sample edits cannot
	// prevent playback. Cube expects a non-null pointer even for the empty bank.
	Landstalker::AudioData::PcmSample sample{};
	sample.rate = delay;
	sample.length = static_cast<uint16_t>(pcm.size());
	const auto directory = Landstalker::PcmSampleTableToYamlText({sample});
	if (Cube_LoadSamples(cube, directory.data(), directory.size(), pcm.data(), pcm.size(), pcm.data(), 0) != CUBE_OK)
		throw std::runtime_error("Cube could not load this PCM sample.");

	// Hold prevents key-off on the next tick. The DAC keeps playing after the
	// sequence ends, and Cube_IsPlaying stays true until the last byte plays.
	constexpr char trigger[] = "channels: {dac: [{cmd: key_off, hold: true}, {sample: 1, length: 1}]}";
	CubeTrackInfo info{};
	if (Cube_LoadTrack(cube, CUBE_PLAY_FIRST_TRACK, trigger, sizeof(trigger) - 1, &info) != CUBE_OK ||
		Cube_Command(cube, CUBE_PLAY_FIRST_TRACK, 0) != CUBE_OK)
		throw std::runtime_error("Cube could not start sample playback.");
	return driver;
}

// A pool entry can be unassigned. Give it a preview command even in that case.
// Follow only chains reachable from it, using the project's sound slot mapping.
Driver Prepare(const Landstalker::GameData& game, Kind kind, std::size_t index)
{
	Driver driver(Cube_Create(RATE), Cube_Destroy);
	if (!driver) throw std::runtime_error("Could not initialise the Cube driver.");
	auto* cube = driver.get();
	const auto music = game.GetMusicData();
	const auto audio = game.GetAudioData();
	if (!music || !audio) throw std::runtime_error("Audio data is unavailable.");

	const bool sfx = kind == Kind::Sfx;
	const auto& slots = sfx ? music->GetSfxSlotMap() : music->GetMusicSlotMap();
	const auto found = std::find(slots.begin(), slots.end(), index);
	const auto first = sfx ? CUBE_PLAY_FIRST_SFX : CUBE_PLAY_FIRST_TRACK;
	const auto start = static_cast<uint8_t>(first + (found == slots.end() ? 0 : found - slots.begin()));
	std::bitset<0x7B> loaded;
	std::vector<uint8_t> pending{start};
	bool samples = false;
	while (!pending.empty())
	{
		const auto id = pending.back();
		pending.pop_back();
		if (loaded.test(id)) continue;
		loaded.set(id);
		auto follow = [&](const auto& channels)
		{
			for (const auto& channel : channels)
			{
				for (const auto& event : channel)
				{
					if (event.is_command && event.value == 0xFF && event.operand.size() == 2 &&
						event.operand[1] == 0 && event.operand[0] > 0 && event.operand[0] < loaded.size())
					{
						pending.push_back(event.operand[0]);
					}
				}
			}
		};
		YAML::Emitter track;
		if (id >= CUBE_PLAY_FIRST_SFX)
		{
			const auto slot = id == start ? index : music->GetSfxSlotMap().at(id - CUBE_PLAY_FIRST_SFX);
			const auto& entry = music->GetSfxPool().at(slot);
			Landstalker::EmitSfxEntryYaml(track, entry);
			follow(entry.entry.channels);
		}
		else
		{
			const auto slot = id == start ? index : music->GetMusicSlotMap().at(id - CUBE_PLAY_FIRST_TRACK);
			const auto& entry = music->GetMusicTrackPool().at(slot);
			Landstalker::EmitMusicTrackYaml(track, entry);
			follow(entry.track.channels);
		}
		CubeTrackInfo info{};
		if (!track.good() || Cube_LoadTrack(cube, id, track.c_str(), track.size(), &info) != CUBE_OK)
			throw std::runtime_error("Cube could not load sound command " + std::to_string(id) + ".");
		samples |= Cube_UsesSamples(cube, id) != 0;
	}

	LoadInstruments(cube, *music, music->GetInstrumentParams());
	if (samples)
	{
		YAML::Emitter directory;
		Landstalker::EmitPcmSampleTableYaml(directory, audio->GetPcmSampleTable());
		const auto& a = audio->GetPcmBank0();
		const auto& b = audio->GetPcmBank1();
		if (Cube_LoadSamples(cube, directory.c_str(), directory.size(), a.data(), a.size(), b.data(), b.size()) != CUBE_OK)
			throw std::runtime_error("Cube could not load the PCM samples.");
	}
	if (Cube_Command(cube, start, 0) != CUBE_OK)
		throw std::runtime_error("Cube could not start playback.");
	return driver;
}
}
