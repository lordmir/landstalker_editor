#include <audio/CubePlayback.h>

#include <algorithm>
#include <stdexcept>
#include <utility>
#include <SDL3/SDL_init.h>

CubePlayback::CubePlayback(CubePreview::Driver driver) : m_driver(std::move(driver)) {}

std::unique_ptr<CubePlayback> CubePlayback::Start(CubePreview::Driver driver)
{
	std::unique_ptr<CubePlayback> player(new CubePlayback(std::move(driver)));
	player->m_initialized = SDL_InitSubSystem(SDL_INIT_AUDIO);
	if (!player->m_initialized) throw std::runtime_error(SDL_GetError());
	const SDL_AudioSpec spec{SDL_AUDIO_S16, 2, CubePreview::RATE};
	player->m_stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, Render, player.get());
	if (!player->m_stream) throw std::runtime_error(SDL_GetError());
	player->SetPaused(false);
	return player;
}

CubePlayback::~CubePlayback()
{
	// Destroying the stream waits for the callback before the driver is released.
	if (m_stream) SDL_DestroyAudioStream(m_stream);
	if (m_initialized) SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

bool CubePlayback::Finished() const
{
	return m_finished && SDL_GetAudioStreamAvailable(m_stream) <= 0;
}

void CubePlayback::SetPaused(bool paused)
{
	if (!(paused ? SDL_PauseAudioStreamDevice(m_stream) : SDL_ResumeAudioStreamDevice(m_stream)))
		throw std::runtime_error(SDL_GetError());
}

CubePlayback::Positions CubePlayback::GetPositions() const
{
	Positions rows;
	rows.fill(-1);
	// SDL serializes the render callback with this lock. Release it before
	// touching any windows, especially when several channels need to scroll.
	if (SDL_LockAudioStream(m_stream))
	{
		for (uint8_t ch = 0; ch < rows.size(); ++ch)
		{
			CubeChannelEvent event{};
			if (Cube_GetChannelEvent(m_driver.get(), ch, 0, &event))
				rows[ch] = static_cast<long>(event.index);
		}
		SDL_UnlockAudioStream(m_stream);
	}
	return rows;
}

void SDLCALL CubePlayback::Render(void* data, SDL_AudioStream* output, int bytes, int)
{
	auto& self = *static_cast<CubePlayback*>(data);
	auto* cube = self.m_driver.get();
	std::array<int16_t, 1024> buffer;
	while (bytes > 0 && !self.m_finished && !self.m_failed)
	{
		const int frames = std::min(512, (bytes - 1) / 4 + 1);
		if (Cube_Render(cube, buffer.data(), frames) != CUBE_OK ||
			!SDL_PutAudioStreamData(output, buffer.data(), frames * 4))
		{
			self.m_failed = true;
			return;
		}
		bytes -= frames * 4;
		if (!Cube_IsPlaying(cube))
		{
			SDL_FlushAudioStream(output);
			self.m_finished = true;
		}
	}
}
