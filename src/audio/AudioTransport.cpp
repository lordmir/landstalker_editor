#include <audio/AudioTransport.h>

#include <audio/CubePlayback.h>
#include <audio/CubePreview.h>
#include <exception>
#include <utility>

#include <wx/button.h>
#include <wx/msgdlg.h>
#include <wx/sizer.h>
#include <wx/stattext.h>

AudioTransport::AudioTransport(wxWindow* parent, std::function<void()> commit, OnPosition onPosition)
	: wxPanel(parent), m_commit(std::move(commit)), m_onPosition(std::move(onPosition)), m_timer(this)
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
		if (m_playback->Failed())
		{
			Stop();
			m_status->SetLabel("Audio output failed");
		}
		else if (m_playback->Finished())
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

void AudioTransport::Select(std::shared_ptr<Landstalker::GameData> game, Kind kind, std::size_t index)
{
	m_kind = kind;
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
		m_playback = CubePlayback::Start(CubePreview::Prepare(*m_game, m_kind, m_index));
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
	try
	{
		m_playback->SetPaused(!m_paused);
		m_paused = !m_paused;
		UpdatePositions();
		UpdateControls();
	}
	catch (const std::exception& ex)
	{
		const auto error = wxString::FromUTF8(ex.what());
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
	if (m_playback)
	{
		m_onPosition(true, m_playback->GetPositions());
	}
	else
	{
		Positions idle;
		idle.fill(-1);
		m_onPosition(false, idle);
	}
}
