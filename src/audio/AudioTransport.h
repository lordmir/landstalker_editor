#ifndef _AUDIO_TRANSPORT_H_
#define _AUDIO_TRANSPORT_H_

#include <audio/AudioSequenceKind.h>
#include <array>
#include <functional>
#include <memory>
#include <wx/panel.h>
#include <wx/timer.h>

namespace Landstalker { class GameData; }
class CubePlayback;
class wxButton;
class wxStaticText;

class AudioTransport final : public wxPanel
{
public:
	using Kind = AudioSequenceKind;
	using Positions = std::array<long, 10>; // Cube channel order, -1 for an idle channel
	using OnPosition = std::function<void(bool active, const Positions&)>;
	AudioTransport(wxWindow* parent, std::function<void()> commit, OnPosition onPosition);
	~AudioTransport() override;
	void Select(std::shared_ptr<Landstalker::GameData> game, Kind kind, std::size_t index);

private:
	void Play();
	void Stop();
	void TogglePause();
	void UpdateControls();
	void UpdatePositions();

	Kind m_kind = Kind::Music;
	std::function<void()> m_commit;
	OnPosition m_onPosition;
	std::shared_ptr<Landstalker::GameData> m_game;
	std::size_t m_index = 0;
	std::unique_ptr<CubePlayback> m_playback;
	wxTimer m_timer;
	wxButton* m_play;
	wxButton* m_pause;
	wxButton* m_stop;
	wxStaticText* m_status;
	bool m_paused = false;
};

#endif // _AUDIO_TRANSPORT_H_
