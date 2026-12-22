#include <audio/AudioTransport.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <stdexcept>
#include <utility>

#include <SDL3/SDL_audio.h>
#include <SDL3/SDL_init.h>
#include <wx/button.h>
#include <wx/msgdlg.h>
#include <wx/sizer.h>
#include <wx/stattext.h>

struct AudioTransport::Playback
{
	explicit Playback(CubePreview::Driver prepared) : driver(std::move(prepared)) {}
	~Playback()
	{
		// Destroying the stream waits for the callback before the driver is released.
		if (stream) SDL_DestroyAudioStream(stream);
		if (initialized) SDL_QuitSubSystem(SDL_INIT_AUDIO);
	}

	void Start()
	{
		initialized = SDL_InitSubSystem(SDL_INIT_AUDIO);
		if (!initialized) throw std::runtime_error(SDL_GetError());
		const SDL_AudioSpec spec{SDL_AUDIO_S16, 2, CubePreview::RATE};
		stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, Render, this);
		if (!stream || !SDL_ResumeAudioStreamDevice(stream)) throw std::runtime_error(SDL_GetError());
	}

	static void SDLCALL Render(void* data, SDL_AudioStream* output, int bytes, int)
	{
		auto& self = *static_cast<Playback*>(data);
		auto* cube = self.driver.get();
		std::array<int16_t, 1024> buffer;
		while (bytes > 0 && !self.finished)
		{
			const int frames = std::min(512, (bytes - 1) / 4 + 1);
			if (Cube_Render(cube, buffer.data(), frames) != CUBE_OK ||
				!SDL_PutAudioStreamData(output, buffer.data(), frames * 4))
			{
				self.failed = true;
				return;
			}
			bytes -= frames * 4;
			if (!Cube_IsPlaying(cube))
			{
				SDL_FlushAudioStream(output);
				self.finished = true;
			}
		}
	}

	CubePreview::Driver driver;
	SDL_AudioStream* stream = nullptr;
	bool initialized = false;
	std::atomic<bool> finished{false};
	std::atomic<bool> failed{false};
};

AudioTransport::AudioTransport(wxWindow* parent, Kind kind, std::function<void()> commit, OnPosition onPosition)
	: wxPanel(parent), m_kind(kind), m_commit(std::move(commit)), m_onPosition(std::move(onPosition)), m_timer(this)
{
	auto* row = new wxBoxSizer(wxHORIZONTAL);
	m_play = new wxButton(this, wxID_ANY, "Play");
	m_pause = new wxButton(this, wxID_ANY, "Pause");
	m_stop = new wxButton(this, wxID_ANY, "Stop");
	m_status = new wxStaticText(this, wxID_ANY, "Stopped");
	for (auto* button : {m_play, m_pause, m_stop})
		row->Add(button, 0, wxLEFT | wxTOP, FromDIP(6));
	row->Add(m_status, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, FromDIP(12));
	SetSizer(row);
	m_play->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Play(); });
	m_pause->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { TogglePause(); });
	m_stop->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Stop(); });
	Bind(wxEVT_TIMER, [this](wxTimerEvent&)
	{
		if (!m_playback) return;
		if (m_playback->failed)
		{
			Stop();
			m_status->SetLabel("Audio output failed");
		}
		else if (m_playback->finished && SDL_GetAudioStreamAvailable(m_playback->stream) <= 0)
		{
			Stop();
		}
		else if (!m_paused)
		{
			UpdatePositions();
		}
	}, m_timer.GetId());
	UpdateControls();
}

AudioTransport::~AudioTransport() = default;

void AudioTransport::Select(std::shared_ptr<Landstalker::GameData> game, std::size_t index)
{
	m_game = std::move(game);
	m_index = index;
	Stop();
}

void AudioTransport::Play()
{
	if (!m_game) return;
	Stop();
	try
	{
		m_commit();
		m_playback = std::make_unique<Playback>(CubePreview::Prepare(*m_game, m_kind, m_index));
		m_playback->Start();
		m_timer.Start(33);
		UpdatePositions();
		UpdateControls();
	}
	catch (const std::exception& ex)
	{
		Stop();
		wxMessageBox(wxString::FromUTF8(ex.what()), "Cannot play sound", wxOK | wxICON_ERROR, this);
	}
}

void AudioTransport::Stop()
{
	m_timer.Stop();
	if (m_playback)
	{
		m_playback.reset();
		UpdatePositions();
	}
	m_paused = false;
	UpdateControls();
}

void AudioTransport::TogglePause()
{
	if (!m_playback) return;
	auto* stream = m_playback->stream;
	if (m_paused ? SDL_ResumeAudioStreamDevice(stream) : SDL_PauseAudioStreamDevice(stream))
	{
		m_paused = !m_paused;
		UpdatePositions();
		UpdateControls();
	}
	else
	{
		const auto error = wxString::FromUTF8(SDL_GetError());
		Stop();
		wxMessageBox(error, "Audio device error", wxOK | wxICON_ERROR, this);
	}
}

void AudioTransport::UpdateControls()
{
	m_play->Enable(m_game != nullptr);
	m_play->SetLabel(m_playback ? "Restart" : "Play");
	m_pause->Enable(m_playback != nullptr);
	m_pause->SetLabel(m_paused ? "Resume" : "Pause");
	m_stop->Enable(m_playback != nullptr);
	m_status->SetLabel(!m_playback ? "Stopped" : m_paused ? "Paused" : "Playing");
	Layout();
}

void AudioTransport::UpdatePositions()
{
	Positions rows;
	rows.fill(-1);
	// SDL serializes the render callback with this lock. Release it before
	// touching any windows, especially when several channels need to scroll.
	if (m_playback && SDL_LockAudioStream(m_playback->stream))
	{
		for (uint8_t ch = 0; ch < rows.size(); ++ch)
		{
			CubeChannelEvent event{};
			if (Cube_GetChannelEvent(m_playback->driver.get(), ch, 0, &event))
				rows[ch] = static_cast<long>(event.index);
		}
		SDL_UnlockAudioStream(m_playback->stream);
	}
	m_onPosition(m_playback != nullptr, rows);
}
