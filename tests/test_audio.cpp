#include <audio/CubePreview.h>
#include <script/CharacterSfxYaml.h>
#include <audio/SoundEventMidi.h>
#include <stdexcept>
#include <audio/AudioPoolYaml.h>
#include <fstream>
#include <random>
#include <landstalker/main/GameData.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <filesystem>

class EditorAudio : public testing::Test
{
protected:
	Landstalker::GameData game;
	void SetUp() override
	{
		if (const char* path = std::getenv("LANDSTALKER_ROM_PATH"); path && *path)
		{
			ASSERT_TRUE(game.Open(Landstalker::Rom(path)));
		}
		else
		{
			const char* project = std::getenv("LANDSTALKER_DISASM_PATH");
			if (!project || !*project) GTEST_SKIP() << "No ROM or disassembly configured";
			const std::filesystem::path root(project);
			if (std::filesystem::exists(root / "metadata/rom_assets.csv") &&
				!std::filesystem::exists(root / "assets_packed"))
				GTEST_SKIP() << "Disassembly assets have not been extracted";
			ASSERT_TRUE(game.Open(root / "landstalker_us.asm"));
		}
	}
};

TEST_F(EditorAudio, RendersMusicAndEffectsWithoutAnAudioDevice)
{
	auto music = game.GetMusicData();
	ASSERT_NE(music, nullptr);

	for (auto kind : {CubePreview::Kind::Music, CubePreview::Kind::Sfx})
	{
		const auto count = kind == CubePreview::Kind::Music
			? music->GetMusicTrackPool().size() : music->GetSfxPool().size();
		bool audible = false;
		for (std::size_t i = 0; i < count; ++i)
		{
			SCOPED_TRACE(i);
			auto driver = CubePreview::Prepare(game, kind, i);
			std::array<int16_t, 8192> pcm{};
			ASSERT_EQ(CUBE_OK, Cube_Render(driver.get(), pcm.data(), pcm.size() / 2));
			audible |= std::any_of(pcm.begin(), pcm.end(), [](int16_t value) { return value != 0; });
		}
		EXPECT_TRUE(audible);
	}

	// A new pool entry must be playable even before it has a sound ID.
	auto pool = music->GetMusicTrackPool();
	ASSERT_FALSE(pool.empty());
	pool.push_back(pool.front());
	music->SetMusicTrackPool(pool);
	EXPECT_NO_THROW(CubePreview::Prepare(game, CubePreview::Kind::Music, pool.size() - 1));
}

TEST_F(EditorAudio, BulkYamlKeepsPoolsSeparateAndRejectsIncompleteImports)
{
	namespace fs = std::filesystem;
	using namespace AudioPoolYaml;
	auto md = game.GetMusicData();
	ASSERT_NE(md, nullptr);
	const auto folder = fs::temp_directory_path() / ("audio-pools-" + std::to_string(std::random_device{}()));
	ASSERT_TRUE(fs::create_directory(folder));
	struct Cleanup
	{
		fs::path path;
		~Cleanup() { std::error_code ec; fs::remove_all(path, ec); }
	} cleanup{folder};

	const auto musicSlots = md->GetMusicSlotMap();
	const auto sfxSlots = md->GetSfxSlotMap();
	auto tracks = md->GetMusicTrackPool();
	auto effects = md->GetSfxPool();
	ASSERT_FALSE(tracks.empty());
	ASSERT_FALSE(effects.empty());
	tracks.push_back(tracks.front());
	tracks.back().name = "Unassigned";
	md->SetMusicTrackPool(tracks);
	Export(*md, Kind::Music, folder);
	Export(*md, Kind::Sfx, folder);

	auto changedTracks = tracks;
	auto changedEffects = effects;
	changedTracks.front().name = "Edited track";
	changedEffects.front().name = "Edited effect";
	md->SetMusicTrackPool(changedTracks);
	md->SetSfxPool(changedEffects);
	Import(*md, Kind::Music, folder);
	EXPECT_TRUE(md->GetMusicTrackPool() == tracks);
	EXPECT_TRUE(md->GetSfxPool() == changedEffects);
	Import(*md, Kind::Sfx, folder);
	EXPECT_TRUE(md->GetSfxPool() == effects);
	EXPECT_EQ(md->GetMusicSlotMap(), musicSlots);
	EXPECT_EQ(md->GetSfxSlotMap(), sfxSlots);

	md->SetMusicTrackPool(changedTracks);
	md->SetSfxPool(changedEffects);
	fs::remove(folder / FileNames(*md, Kind::Music).back());
	std::ofstream(folder / FileNames(*md, Kind::Sfx).back()) << "channels: [";
	EXPECT_THROW(Import(*md, Kind::Music, folder), std::runtime_error);
	EXPECT_THROW(Import(*md, Kind::Sfx, folder), std::runtime_error);
	EXPECT_TRUE(md->GetMusicTrackPool() == changedTracks);
	EXPECT_TRUE(md->GetSfxPool() == changedEffects);
}

TEST_F(EditorAudio, SamplePreviewUsesDacDelayAndPlaysPastTrigger)
{
	const auto music = game.GetMusicData();
	ASSERT_NE(music, nullptr);
	EXPECT_THROW(CubePreview::PrepareSample(*music, {}, 1), std::runtime_error);

	// Use a repeating waveform long enough to outlast the single DAC trigger.
	std::vector<uint8_t> pcm(4096);
	for (std::size_t i = 0; i < pcm.size(); ++i)
		pcm[i] = i % 64 < 32 ? 48 : 208;
	auto render = [&](uint8_t delay)
	{
		auto driver = CubePreview::PrepareSample(*music, pcm, delay);
		std::array<int16_t, 512> block{};
		int frames = 0;
		bool heardTail = false;
		while (Cube_IsPlaying(driver.get()) && frames < CubePreview::RATE * 2)
		{
			EXPECT_EQ(CUBE_OK, Cube_Render(driver.get(), block.data(), block.size() / 2));
			frames += block.size() / 2;
			if (frames > CubePreview::RATE / 5)
			{
				const auto [lo, hi] = std::minmax_element(block.begin(), block.end());
				heardTail |= *hi - *lo > 100;
			}
		}
		EXPECT_TRUE(heardTail);
		EXPECT_FALSE(Cube_IsPlaying(driver.get()));
		return frames;
	};
	const int fast = render(1);
	const int slow = render(32);
	EXPECT_GT(slow, fast * 2);
}

TEST(AudioSequenceMidi, ChecksChannelLayoutsBeforeLookingUpLabels)
{
	using Landstalker::MusicData;
	MusicData::SfxPoolEntry effect{};
	for (auto type : {1, 2})
	{
		effect.entry.type = static_cast<uint8_t>(type);
		const auto count = type == 1 ? MusicData::SFX_FULL_CHANNEL_COUNT : MusicData::SFX_OVERLAY_CHANNEL_COUNT;
		effect.entry.channels.clear();
		EXPECT_THROW(ExportSfxEntryAsMidi(effect), std::invalid_argument);
		effect.entry.channels.resize(count);
		EXPECT_NO_THROW(ExportSfxEntryAsMidi(effect));
		effect.entry.channels.emplace_back();
		EXPECT_THROW(ExportSfxEntryAsMidi(effect), std::invalid_argument);
	}
}

TEST_F(EditorAudio, CharacterSoundsValidateBeforeReplacing)
{
	auto strings = game.GetStringData();
	ASSERT_GE(strings->GetSpecialCharNameCount(), 2u);
	const auto original = strings->ExportSpecialCharTalkSfxYaml();
	ApplyCharacterSfxYaml(YAML::Load("SpecialCharTalkSfx: {0: 0x42}"), *strings);
	EXPECT_EQ(0x42, strings->GetCharacterTalkSound(0));
	EXPECT_EQ(0, strings->GetCharacterTalkSound(1));
	const auto before = strings->ExportSpecialCharTalkSfxYaml();
	for (const auto* invalid : { "", "Other: {}", "SpecialCharTalkSfx: [1, 2]",
		"SpecialCharTalkSfx: {0: 1, 1: 0xff}", "SpecialCharTalkSfx: {0: 1, 0: 2}",
		"SpecialCharTalkSfx: {0: 1, 256: 2}", "SpecialCharTalkSfx: {0: 1, 1: bad}" })
	{
		EXPECT_THROW(ApplyCharacterSfxYaml(YAML::Load(invalid), *strings), std::exception);
		EXPECT_EQ(before, strings->ExportSpecialCharTalkSfxYaml());
	}
	ApplyCharacterSfxYaml(YAML::Load(original), *strings);
	EXPECT_EQ(original, strings->ExportSpecialCharTalkSfxYaml());
}

TEST_F(EditorAudio, InstrumentPreviewUsesCurrentPatchAndStops)
{
	auto music = game.GetMusicData();
	auto params = music->GetInstrumentParams();
	params.ym_levels[0] |= 0x80;
	params.slots_per_algo[0] |= 0xF0;
	music->SetInstrumentParams(params);
	auto patches = music->GetYmInstruments();
	EXPECT_THROW(CubePreview::PrepareInstrument(*music, patches.size()), std::out_of_range);
	auto render = [&]()
	{
		auto driver = CubePreview::PrepareInstrument(*music, 9);
		std::vector<int16_t> pcm(CubePreview::RATE * 2 * 4);
		EXPECT_EQ(CUBE_OK, Cube_Render(driver.get(), pcm.data(), pcm.size() / 2));
		EXPECT_FALSE(Cube_IsPlaying(driver.get()));
		return pcm;
	};
	const auto original = render();
	EXPECT_TRUE(std::any_of(original.begin(), original.end(), [](int16_t v) { return v != 0; }));
	// Set every operator to maximum attenuation without saving the project.
	std::fill_n(patches[9].begin() + 4, 4, 127);
	music->SetYmInstruments(patches);
	EXPECT_NE(original, render());
	EXPECT_EQ(patches, music->GetYmInstruments());
	EXPECT_EQ(params, music->GetInstrumentParams());
}

TEST_F(EditorAudio, ParameterPreviewsIsolateSelectedStepsAndStop)
{
	using CubePreview::Parameter;
	auto music = game.GetMusicData();
	auto params = music->GetInstrumentParams();
	auto render = [&](Parameter parameter)
	{
		music->SetInstrumentParams(params);
		auto driver = CubePreview::PrepareParameter(*music, parameter, 15);
		std::vector<int16_t> pcm(CubePreview::RATE * 2 * 4);
		EXPECT_EQ(CUBE_OK, Cube_Render(driver.get(), pcm.data(), pcm.size() / 2));
		EXPECT_FALSE(Cube_IsPlaying(driver.get()));
		EXPECT_EQ(params, music->GetInstrumentParams());
		return pcm;
	};
	params.psg_envelopes[15] = {0x8F, 0x80};
	params.pitch_effects[15] = {0x81};
	const auto steady = render(Parameter::Envelope);
	EXPECT_TRUE(std::any_of(steady.begin(), steady.end(), [](int16_t v) { return v != 0; }));
	EXPECT_EQ(steady, render(Parameter::PitchEffect));
	params.pitch_effects[15] = {5, 5, 0x81};
	EXPECT_NE(steady, render(Parameter::PitchEffect));
	params.psg_envelopes[15] = {0x8F, 0x8A};
	EXPECT_NE(steady, render(Parameter::Envelope));
	params.psg_envelopes[15] = {0x0F};
	EXPECT_EQ(steady, render(Parameter::Envelope));
	EXPECT_THROW(CubePreview::PrepareParameter(*music, Parameter::Envelope, 16), std::out_of_range);
}
