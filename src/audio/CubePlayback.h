#ifndef _CUBE_PLAYBACK_H_
#define _CUBE_PLAYBACK_H_

#include <audio/CubePreview.h>

#include <array>
#include <atomic>
#include <SDL3/SDL_audio.h>

// Owns one preview and its audio device. Destroy the player to stop playback.
class CubePlayback
{
public:
	using Positions = std::array<long, 10>;
	static std::unique_ptr<CubePlayback> Start(CubePreview::Driver driver);
	~CubePlayback();

	bool Finished() const;
	bool Failed() const { return m_failed; }
	void SetPaused(bool paused);
	Positions GetPositions() const;

private:
	explicit CubePlayback(CubePreview::Driver driver);
	static void SDLCALL Render(void* data, SDL_AudioStream* output, int bytes, int total);

	CubePreview::Driver m_driver;
	SDL_AudioStream* m_stream = nullptr;
	bool m_initialized = false;
	std::atomic<bool> m_finished{false};
	std::atomic<bool> m_failed{false};
};

#endif // _CUBE_PLAYBACK_H_
