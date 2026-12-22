#ifndef LANDSTALKER_AUDIO_TRANSPORT_H
#define LANDSTALKER_AUDIO_TRANSPORT_H

#include <audio/CubePreview.h>
#include <functional>
#include <memory>
#include <wx/panel.h>
#include <wx/timer.h>

class wxButton;
class wxStaticText;

class AudioTransport final : public wxPanel
{
public:
	using Kind = CubePreview::Kind;
	AudioTransport(wxWindow* parent, Kind kind, std::function<void()> commit);
	~AudioTransport() override;
	void Select(std::shared_ptr<Landstalker::GameData> game, std::size_t index);

private:
	struct Playback;
	void Play();
	void Stop();
	void TogglePause();
	void UpdateControls();

	const Kind m_kind;
	std::function<void()> m_commit;
	std::shared_ptr<Landstalker::GameData> m_game;
	std::size_t m_index = 0;
	std::unique_ptr<Playback> m_playback;
	wxTimer m_timer;
	wxButton* m_play;
	wxButton* m_pause;
	wxButton* m_stop;
	wxStaticText* m_status;
	bool m_paused = false;
};

#endif
