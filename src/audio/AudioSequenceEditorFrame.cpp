#include <audio/AudioTransport.h>
#include <audio/AudioSequenceEditorFrame.h>

#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <wx/wupdlock.h>

#include <wx/filedlg.h>
#include <wx/msgdlg.h>
#include <wx/sizer.h>
#include <wx/scrolwin.h>
#include <wx/spinctrl.h>
#include <wx/statbox.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

#include <audio/SoundEventMidi.h>
#include <landstalker/audio/SoundEventYaml.h>
#include <audio/YamlIo.h>

enum MENU_IDS
{
	ID_FILE_ADD_ENTRY = 20700,
	ID_FILE_DELETE_ENTRY,
	ID_FILE_EXPORT_YAML,
	ID_FILE_IMPORT_YAML,
	ID_FILE_EXPORT_MIDI,
	ID_FILE_EXPORT_ALL,
	ID_FILE_IMPORT_ALL
};

namespace
{
	using Landstalker::MusicData;

	constexpr std::array<const char*, MusicData::MUSIC_CHANNEL_COUNT> CHANNEL_LABELS = {
		"FM 1", "FM 2", "FM 3", "FM 4", "FM 5", "DAC (ch 6)", "PSG 1", "PSG 2", "PSG 3", "PSG Noise"
	};

	constexpr std::array<const char*, MusicData::SFX_OVERLAY_CHANNEL_COUNT> OVERLAY_CHANNEL_LABELS = {
		"FM 4 (overlay)", "FM 5 (overlay)", "FM 6 (overlay)"
	};

	bool IsFullType(uint8_t type) { return type == 1; }

	std::size_t ChannelCountForType(uint8_t type)
	{
		return IsFullType(type) ? MusicData::SFX_FULL_CHANNEL_COUNT : MusicData::SFX_OVERLAY_CHANNEL_COUNT;
	}

	MusicData::SfxEntry MakeBlankSfx()
	{
		MusicData::SfxEntry entry;
		entry.type = 2; // overlay, matching the base game's own convention for a do-nothing entry
		const std::vector<uint8_t> stop = { 0xFF, 0x00, 0x00 };
		entry.channels.assign(MusicData::SFX_OVERLAY_CHANNEL_COUNT, MusicData::DecodeEventStream(stop));
		return entry;
	}

	static_assert(MusicData::MUSIC_CHANNEL_COUNT == MusicData::SFX_FULL_CHANNEL_COUNT);

	template<typename Pool>
	std::string UniqueName(const Pool& pool, const std::string& base, std::size_t exclude)
	{
		auto name = base;
		for (int suffix = 2; ; ++suffix)
		{
			bool taken = false;
			for (std::size_t i = 0; i < pool.size(); ++i)
			{
				if (i != exclude && pool[i].name == name) { taken = true; break; }
			}
			if (!taken) return name;
			name = base + " (" + std::to_string(suffix) + ")";
		}
	}

	MusicData::MusicTrack MakeBlankTrack()
	{
		MusicData::MusicTrack track;
		track.tempo = 200;
		const std::vector<uint8_t> stop = { 0xFF, 0x00, 0x00 };
		for (auto& ch : track.channels)
		{
			ch = MusicData::DecodeEventStream(stop);
		}
		return track;
	}
}

AudioSequenceEditorFrame::AudioSequenceEditorFrame(wxWindow* parent, ImageList* imglst)
	: EditorFrame(parent, wxID_ANY, imglst)
{
	BuildUI();
}

bool AudioSequenceEditorFrame::HasEntry() const
{
	if (!m_gd) return false;
	const auto md = m_gd->GetMusicData();
	return m_index < (IsMusic() ? md->GetMusicTrackPool().size() : md->GetSfxPool().size());
}

AudioSequenceEditorFrame::EventStream AudioSequenceEditorFrame::GetChannelEvents(std::size_t channel) const
{
	if (!HasEntry() || channel >= m_visible_channels) return {};
	const auto md = m_gd->GetMusicData();
	if (IsMusic()) return md->GetMusicTrackPool()[m_index].track.channels[channel];
	const auto& channels = md->GetSfxPool()[m_index].entry.channels;
	return channel < channels.size() ? channels[channel] : EventStream{};
}

bool AudioSequenceEditorFrame::SetChannelEvents(std::size_t channel, const EventStream& events)
{
	if (!HasEntry() || channel >= m_visible_channels) return false;
	auto md = m_gd->GetMusicData();
	if (IsMusic())
	{
		auto pool = md->GetMusicTrackPool();
		pool[m_index].track.channels[channel] = events;
		md->SetMusicTrackPool(pool);
		RefreshSizeLabel();
	}
	else
	{
		auto pool = md->GetSfxPool();
		if (channel >= pool[m_index].entry.channels.size()) return false;
		pool[m_index].entry.channels[channel] = events;
		md->SetSfxPool(pool);
	}
	return true;
}

void AudioSequenceEditorFrame::BuildUI()
{
	wxWindowUpdateLocker lock(this);
	m_panel = new wxScrolledWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize,
		wxHSCROLL | wxVSCROLL | wxTAB_TRAVERSAL);
	m_panel->SetScrollRate(16, 16);

	auto* top = new wxBoxSizer(wxVERTICAL);

	auto* header = new wxBoxSizer(wxHORIZONTAL);
	m_index_label = new wxStaticText(m_panel, wxID_ANY, wxEmptyString);
	header->Add(m_index_label, 1, wxALIGN_CENTER_VERTICAL);
	top->Add(header, 0, wxEXPAND | wxALL, 8);

	auto* detail_box = new wxStaticBoxSizer(wxVERTICAL, m_panel, "Track Details");
	wxStaticBox* detail_panel = detail_box->GetStaticBox();
	m_detail_box = detail_panel;
	auto* detail_grid = new wxFlexGridSizer(2, wxSize(8, 6));
	detail_grid->AddGrowableCol(1);
	detail_grid->Add(new wxStaticText(detail_panel, wxID_ANY, "Name"), 0, wxALIGN_CENTER_VERTICAL);
	m_name_ctrl = new wxTextCtrl(detail_panel, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
		wxTE_PROCESS_ENTER);
	m_name_ctrl->Bind(wxEVT_TEXT_ENTER, [this](wxCommandEvent&) { CommitPendingEdits(); });
	m_name_ctrl->Bind(wxEVT_KILL_FOCUS, [this](wxFocusEvent& e) { e.Skip(); CommitPendingEdits(); });
	detail_grid->Add(m_name_ctrl, 1, wxEXPAND);

	detail_box->Add(detail_grid, 0, wxEXPAND | wxALL, 6);
	m_music_fields = new wxFlexGridSizer(2, wxSize(8, 6));
	m_music_fields->Add(new wxStaticText(detail_panel, wxID_ANY, "Tempo"), 0, wxALIGN_CENTER_VERTICAL);
	auto* tempo_sizer = new wxBoxSizer(wxHORIZONTAL);
	m_tempo_ctrl = new wxSpinCtrl(detail_panel, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
		wxSP_ARROW_KEYS, 0, 255, 200);
	m_tempo_ctrl->Bind(wxEVT_KILL_FOCUS, [this](wxFocusEvent& e) { e.Skip(); CommitPendingEdits(); });
	tempo_sizer->Add(m_tempo_ctrl, 0, wxRIGHT, 8);
	m_tempo_hz_label = new wxStaticText(detail_panel, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(80, -1));
	tempo_sizer->Add(m_tempo_hz_label, 0, wxALIGN_CENTER_VERTICAL);
	auto update_tempo_hz = [this]()
	{
		m_tempo_hz_label->SetLabel(wxString::Format("%.2f Hz", MusicData::GetTempoHz(
			static_cast<uint8_t>(m_tempo_ctrl->GetValue()))));
	};
	m_tempo_ctrl->Bind(wxEVT_TEXT, [update_tempo_hz](wxCommandEvent&) { update_tempo_hz(); });
	m_tempo_ctrl->Bind(wxEVT_SPINCTRL, [this, update_tempo_hz](wxSpinEvent&) { update_tempo_hz(); CommitPendingEdits(); });
	m_music_fields->Add(tempo_sizer, 0);

	m_music_fields->Add(new wxStaticText(detail_panel, wxID_ANY, "Autofade (frames, 0 = never)"), 0, wxALIGN_CENTER_VERTICAL);
	m_autofade_ctrl = new wxSpinCtrl(detail_panel, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
		wxSP_ARROW_KEYS, 0, 65535, 0);
	m_autofade_ctrl->Bind(wxEVT_SPINCTRL, [this](wxSpinEvent&) { CommitPendingEdits(); });
	m_autofade_ctrl->Bind(wxEVT_KILL_FOCUS, [this](wxFocusEvent& e) { e.Skip(); CommitPendingEdits(); });
	m_music_fields->Add(m_autofade_ctrl, 0);

	m_music_fields->Add(new wxStaticText(detail_panel, wxID_ANY, "Size"), 0, wxALIGN_CENTER_VERTICAL);
	m_size_label = new wxStaticText(detail_panel, wxID_ANY, wxEmptyString);
	m_music_fields->Add(m_size_label, 0, wxALIGN_CENTER_VERTICAL);
	detail_box->Add(m_music_fields, 0, wxEXPAND | wxLEFT | wxRIGHT, 6);
	m_sfx_fields = new wxFlexGridSizer(2, wxSize(8, 6));
	m_sfx_fields->Add(new wxStaticText(detail_panel, wxID_ANY, "Type"), 0, wxALIGN_CENTER_VERTICAL);
	auto* type_sizer = new wxBoxSizer(wxHORIZONTAL);
	m_type_ctrl = new wxSpinCtrl(detail_panel, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
		wxSP_ARROW_KEYS, 1, 255, 2);
	m_type_ctrl->Bind(wxEVT_SPINCTRL, [this](wxSpinEvent&) { CommitPendingEdits(); });
	m_type_ctrl->Bind(wxEVT_KILL_FOCUS, [this](wxFocusEvent& e) { e.Skip(); CommitPendingEdits(); });
	type_sizer->Add(m_type_ctrl, 0, wxRIGHT, 8);
	m_type_note = new wxStaticText(detail_panel, wxID_ANY, wxEmptyString);
	type_sizer->Add(m_type_note, 0, wxALIGN_CENTER_VERTICAL);
	m_sfx_fields->Add(type_sizer, 0);

	detail_box->Add(m_sfx_fields, 0, wxEXPAND | wxLEFT | wxRIGHT, 6);
	m_usage_label = new wxStaticText(detail_panel, wxID_ANY, wxEmptyString);
	detail_box->Add(m_usage_label, 0, wxALL, 6);
	m_transport = new AudioTransport(detail_panel, [this] { CommitPendingEdits(); },
		[this](bool active, const AudioTransport::Positions& rows)
		{
			m_type_ctrl->Enable(!active);
			const std::size_t offset = m_visible_channels == MusicData::SFX_OVERLAY_CHANNEL_COUNT ? 3 : 0;
			for (std::size_t ch = 0; ch < m_visible_channels; ++ch)
				m_columns[ch]->SetPlayback(active, rows[ch + offset]);
		});
	detail_box->Add(m_transport, 0, wxEXPAND | wxBOTTOM, 6);
	Bind(wxEVT_SHOW, [this](wxShowEvent& event)
	{
		if (!event.IsShown())
		{
			CommitPendingEdits();
			m_transport->Select(nullptr, m_kind, 0);
		}
		event.Skip();
	});
	top->Add(detail_box, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);

	auto* channels_box = new wxStaticBoxSizer(wxVERTICAL, m_panel, "Channel Data");
	m_channel_box = channels_box->GetStaticBox();
	channels_box->Add(new wxStaticText(channels_box->GetStaticBox(), wxID_ANY,
		"One event per row. Double-click (or Enter) a row to edit it; the toolbar or right-click "
		"menu inserts new events. Assign playback IDs in Audio > Bank Mapping."),
		0, wxALL, 6);
	m_channels_sizer = new wxBoxSizer(wxHORIZONTAL);
	for (std::size_t ch = 0; ch < MusicData::MUSIC_CHANNEL_COUNT; ++ch)
	{
		m_columns[ch] = std::make_unique<SoundEventListColumn>(channels_box->GetStaticBox(), CHANNEL_LABELS[ch],
			MusicChannelKind(ch),
			[this, ch]() { return GetChannelEvents(ch); },
			[this, ch](const EventStream& events) { return SetChannelEvents(ch, events); });
		// Proportion 0: each column keeps its own natural (narrow) width rather than stretching
		// to fill the row - ten of them then comfortably fit a normal window width. wxEXPAND still
		// applies on the sizer's cross axis, so columns still stretch to fill the row's height.
		m_channels_sizer->Add(m_columns[ch]->GetSizer(), 0, wxEXPAND | wxALL, 4);
	}
	channels_box->Add(m_channels_sizer, 1, wxEXPAND);
	top->Add(channels_box, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);

	m_panel->SetSizer(top);

	auto* outer = new wxBoxSizer(wxVERTICAL);
	outer->Add(m_panel, 1, wxEXPAND);
	SetSizer(outer);

	Bind(wxEVT_CHAR_HOOK, &AudioSequenceEditorFrame::OnCharHook, this);

	LoadDetail();
	Layout();
}

bool AudioSequenceEditorFrame::Open(Kind kind, std::size_t index)
{
	if (!m_gd) return false;
	if (IsShown()) CommitPendingEdits();
	if (kind != m_kind) m_panel->Scroll(0, 0);
	m_kind = kind;
	m_index = index;
	LoadDetail();
	return HasEntry();
}

void AudioSequenceEditorFrame::SetGameData(std::shared_ptr<Landstalker::GameData> gd)
{
	m_gd = gd;
	m_index = NO_SELECTION;
	LoadDetail();
}

void AudioSequenceEditorFrame::ClearGameData()
{
	SetGameData(nullptr);
}

void AudioSequenceEditorFrame::RefreshSizeLabel()
{
	if (!IsMusic() || !HasEntry()) return;
	const auto& track = m_gd->GetMusicData()->GetMusicTrackPool()[m_index].track;
	const auto size = MusicData::GetMusicTrackSize(track);
	m_size_label->SetLabel(wxString::Format("%zu bytes (%04zXh), including the 24-byte header", size, size));
}

void AudioSequenceEditorFrame::RefreshChannelLists()
{
	const auto type = static_cast<uint8_t>(m_type_ctrl->GetValue());
	const bool overlay = !IsMusic() && !IsFullType(type);
	const auto count = IsMusic() ? m_columns.size() : ChannelCountForType(type);
	if (!IsMusic()) m_type_note->SetLabel(overlay ? "Overlay (3 channels: FM4-6)" : "Full effect (10 channels)");
	if (count != m_visible_channels)
	{
		m_visible_channels = count;
		for (std::size_t ch = 0; ch < m_columns.size(); ++ch)
		{
			auto& col = *m_columns[ch];
			const bool visible = ch < count;
			col.GetBoxWindow()->Show(visible);
			m_channels_sizer->Show(col.GetSizer(), visible, true);
			if (!visible) continue;
			col.SetLabel(overlay ? OVERLAY_CHANNEL_LABELS[ch] : CHANNEL_LABELS[ch]);
			col.SetChannelKind(overlay ? SfxOverlayChannelKind(ch) : MusicChannelKind(ch));
		}
	}
	for (std::size_t ch = 0; ch < count; ++ch) m_columns[ch]->Refresh();
	m_panel->FitInside();
	m_panel->Layout();
}

void AudioSequenceEditorFrame::LoadDetail()
{
	wxWindowUpdateLocker lock(m_panel);
	m_populating = true;
	const bool selected = HasEntry();
	m_transport->Select(selected ? m_gd : nullptr, m_kind, selected ? m_index : 0);
	m_detail_box->SetLabel(IsMusic() ? "Track Details" : "SFX Details");
	m_detail_box->Enable(selected);
	m_channel_box->Enable(selected);
	m_music_fields->ShowItems(IsMusic());
	m_sfx_fields->ShowItems(!IsMusic());
	if (IsShown()) RefreshMenu();
	if (!selected)
	{
		m_index_label->SetLabel(wxEmptyString);
		m_name_ctrl->ChangeValue(wxEmptyString);
		m_tempo_ctrl->SetValue(0);
		m_tempo_hz_label->SetLabel(wxEmptyString);
		m_autofade_ctrl->SetValue(0);
		m_type_ctrl->SetValue(2);
		m_usage_label->SetLabel(wxEmptyString);
		m_size_label->SetLabel(wxEmptyString);
	}
	else
	{
		const auto md = m_gd->GetMusicData();
		m_index_label->SetLabel(wxString::Format(IsMusic() ? "Music - Pool entry %zu" : "SFX - Pool entry %zu", m_index));
		if (IsMusic())
		{
			const auto& entry = md->GetMusicTrackPool()[m_index];
			m_name_ctrl->ChangeValue(entry.name);
			m_tempo_ctrl->SetValue(entry.track.tempo);
			m_tempo_hz_label->SetLabel(wxString::Format("%.2f Hz", MusicData::GetTempoHz(entry.track.tempo)));
			m_autofade_ctrl->SetValue(entry.track.autofade_frames);
			RefreshSizeLabel();
		}
		else
		{
			const auto& entry = md->GetSfxPool()[m_index];
			m_name_ctrl->ChangeValue(entry.name);
			m_type_ctrl->SetValue(entry.entry.type);
		}
		const auto& slots = IsMusic() ? md->GetMusicSlotMap() : md->GetSfxSlotMap();
		m_usage_label->SetLabel(wxString::Format("Used by %zu slot(s)", static_cast<std::size_t>(
			std::count(slots.begin(), slots.end(), m_index))));
	}
	RefreshChannelLists();
	m_populating = false;
}

void AudioSequenceEditorFrame::CommitPendingEdits()
{
	if (m_populating || !HasEntry()) return;
	auto md = m_gd->GetMusicData();
	const auto name = m_name_ctrl->GetValue().ToStdString();
	if (IsMusic())
	{
		const auto tempo = static_cast<uint8_t>(m_tempo_ctrl->GetValue());
		const auto fade = static_cast<uint16_t>(m_autofade_ctrl->GetValue());
		const auto& current = md->GetMusicTrackPool()[m_index];
		if (current.name == name && current.track.tempo == tempo && current.track.autofade_frames == fade) return;
		auto pool = md->GetMusicTrackPool();
		auto& entry = pool[m_index];
		entry.name = name;
		entry.track.tempo = tempo;
		entry.track.autofade_frames = fade;
		md->SetMusicTrackPool(pool);
	}
	else
	{
		auto type = static_cast<uint8_t>(m_type_ctrl->GetValue());
		const auto& current = md->GetSfxPool()[m_index];
		const auto count = ChannelCountForType(type);
		const auto& channels = current.entry.channels;
		if (current.entry.type != type && channels.size() > count)
		{
			const EventStream stop{ MakeDefaultSoundEvent(SoundEventInsertKind::End) };
			const bool loses_data = std::any_of(channels.begin() + count, channels.end(),
				[&](const auto& stream) { return !stream.empty() && stream != stop; });
			if (loses_data)
			{
				// Showing the dialog can itself deliver a kill-focus event.
				m_populating = true;
				const int answer = wxMessageBox("Switching to an overlay keeps the first three channels "
					"and discards events in channels 4 to 10. Continue?", "Change SFX Type",
					wxYES_NO | wxNO_DEFAULT | wxICON_WARNING, this);
				if (answer != wxYES)
				{
					type = current.entry.type;
					m_type_ctrl->SetValue(type);
				}
				m_populating = false;
			}
		}
		const bool changed = current.entry.type != type;
		if (!changed && current.name == name) return;
		auto pool = md->GetSfxPool();
		auto& entry = pool[m_index];
		entry.name = name;
		entry.entry.type = type;
		if (changed)
			entry.entry.channels.resize(ChannelCountForType(type), MusicData::DecodeEventStream({0xFF, 0, 0}));
		md->SetSfxPool(pool);
		if (changed && IsFullType(type) != (m_visible_channels == m_columns.size()))
		{
			wxWindowUpdateLocker lock(m_panel);
			m_panel->Scroll(0, 0);
			RefreshChannelLists();
		}
	}
}

void AudioSequenceEditorFrame::OnCharHook(wxKeyEvent& evt)
{
	if (!HasEntry()) { evt.Skip(); return; }
	const int code = evt.GetKeyCode();

	// Shortcuts only apply while a channel column's list has keyboard focus - otherwise
	// these keys need to reach the Name field, spin controls, etc. normally.
	SoundEventListColumn* active = nullptr;
	for (auto& col : m_columns)
	{
		if (col->HasListFocus()) { active = col.get(); break; }
	}
	if (!active)
	{
		evt.Skip();
		return;
	}

	if (evt.GetModifiers() == wxMOD_NONE && code >= '0' && code <= '9')
	{
		const auto ch = static_cast<std::size_t>(code == '0' ? 9 : code - '1');
		if (ch < m_visible_channels) m_columns[ch]->SetFocus();
		return;
	}
	if (evt.GetModifiers() == wxMOD_NONE && code == WXK_DELETE) { active->DeleteSelected(); return; }
	if (evt.GetModifiers() == wxMOD_SHIFT && code == WXK_UP) { active->MoveSelected(-1); return; }
	if (evt.GetModifiers() == wxMOD_SHIFT && code == WXK_DOWN) { active->MoveSelected(1); return; }
	if (evt.GetModifiers() != wxMOD_NONE) { evt.Skip(); return; }

	switch (code)
	{
	case 'R': active->InsertDefault(SoundEventInsertKind::Rest); return;
	case 'N': active->InsertDefault(SoundEventInsertKind::Note); return;
	case 'M': active->InsertDefault(SoundEventInsertKind::LoopSetMarkerA); return;
	case 'T': active->InsertDefault(SoundEventInsertKind::Transpose); return;
	case 'B': active->InsertDefault(SoundEventInsertKind::Vibrato); return;
	case 'I': active->InsertDefault(SoundEventInsertKind::Instrument); return;
	case 'V': active->InsertDefault(SoundEventInsertKind::Volume); return;
	case 'P': active->InsertDefault(SoundEventInsertKind::Pan); return;
	case 'K': active->InsertDefault(SoundEventInsertKind::KeyOff); return;
	case 'L': active->InsertDefault(SoundEventInsertKind::LoopBegin); return;
	case 'E': active->InsertDefault(SoundEventInsertKind::LoopEnd); return;
	case 'O': active->InsertDefault(SoundEventInsertKind::LoopPlayOnceA); return;
	case 'J': active->InsertDefault(SoundEventInsertKind::LoopJumpToMarkerB); return;
	case 'S': active->InsertDefault(SoundEventInsertKind::End); return;
	default: break;
	}
	evt.Skip();
}


namespace
{
	constexpr std::array<const char*, 7> MUSIC_MENU = {
		"Add New Track", "Delete This Track", "Export Track as YAML...", "Import Track from YAML...",
		"Export Track as MIDI...", "Export All Music as YAML...", "Import All Music from YAML..."
	};
	constexpr std::array<const char*, 7> SFX_MENU = {
		"Add New SFX", "Delete This SFX", "Export SFX as YAML...", "Import SFX from YAML...",
		"Export SFX as MIDI...", "Export All SFX as YAML...", "Import All SFX from YAML..."
	};
}

void AudioSequenceEditorFrame::InitMenu(wxMenuBar& menu, ImageList&) const
{
	ClearMenu(menu);
	auto& file = *menu.GetMenu(menu.FindMenu("File"));
	const auto& labels = IsMusic() ? MUSIC_MENU : SFX_MENU;
	for (int i = 0; i < static_cast<int>(labels.size()); ++i)
		AddMenuItem(file, i, ID_FILE_ADD_ENTRY + i, labels[i]);
	RefreshMenu();
}

void AudioSequenceEditorFrame::RefreshMenu() const
{
	const auto& labels = IsMusic() ? MUSIC_MENU : SFX_MENU;
	for (int i = 0; i < static_cast<int>(labels.size()); ++i)
	{
		if (auto* item = GetMenuItem(ID_FILE_ADD_ENTRY + i))
		{
			if (item->GetItemLabel() != labels[i]) item->SetItemLabel(labels[i]);
			item->Enable(i == 0 ? m_gd != nullptr : HasEntry());
		}
	}
}

void AudioSequenceEditorFrame::OnMenuClick(wxMenuEvent& evt)
{
	const int id = evt.GetId();
	if (!m_gd || id < ID_FILE_ADD_ENTRY || id > ID_FILE_IMPORT_ALL) return;
	if (id != ID_FILE_ADD_ENTRY && !HasEntry()) return;
	CommitPendingEdits();
	auto md = m_gd->GetMusicData();
	switch (id)
	{
	case ID_FILE_ADD_ENTRY: AddEntry(); break;
	case ID_FILE_DELETE_ENTRY: DeleteEntry(); break;
	case ID_FILE_EXPORT_YAML: OnExportYaml(); break;
	case ID_FILE_IMPORT_YAML: OnImportYaml(); break;
	case ID_FILE_EXPORT_MIDI: OnExportMidi(); break;
	case ID_FILE_EXPORT_ALL: ExportPoolWithDialog(this, *md, m_kind); break;
	case ID_FILE_IMPORT_ALL:
		if (ImportPoolWithDialog(this, *md, m_kind)) RebuildTree();
		break;
	}
}

void AudioSequenceEditorFrame::RebuildTree()
{
	const auto md = m_gd->GetMusicData();
	wxString path = IsMusic() ? "Audio/Music" : "Audio/SFX";
	if (HasEntry())
	{
		const auto& name = IsMusic() ? md->GetMusicTrackPool()[m_index].name : md->GetSfxPool()[m_index].name;
		path += "/" + (name.empty() ? wxString("(unnamed)") : wxString(name));
	}
	// The rebuild is asynchronous. Prevent a late focus event writing the old fields
	// into an imported entry or the successor of a deleted entry.
	m_index = NO_SELECTION;
	LoadDetail();
	FireEvent(EVT_REBUILD_NAV_TREE, path, 0);
}

void AudioSequenceEditorFrame::AddEntry()
{
	auto md = m_gd->GetMusicData();
	if (IsMusic())
	{
		auto pool = md->GetMusicTrackPool();
		m_index = pool.size();
		pool.push_back({ UniqueName(pool, "Track " + std::to_string(m_index), m_index), MakeBlankTrack() });
		md->SetMusicTrackPool(pool);
	}
	else
	{
		auto pool = md->GetSfxPool();
		m_index = pool.size();
		pool.push_back({ UniqueName(pool, "SFX " + std::to_string(m_index), m_index), MakeBlankSfx() });
		md->SetSfxPool(pool);
	}
	RebuildTree();
}

void AudioSequenceEditorFrame::DeleteEntry()
{
	auto md = m_gd->GetMusicData();
	auto slots = IsMusic() ? md->GetMusicSlotMap() : md->GetSfxSlotMap();
	const auto usage = std::count(slots.begin(), slots.end(), m_index);
	if (usage)
	{
		wxMessageBox(wxString::Format("This entry is assigned to %ld slot(s). Reassign them in Audio > Bank Mapping first.",
			static_cast<long>(usage)), IsMusic() ? "Delete Track" : "Delete SFX", wxOK | wxICON_WARNING, this);
		return;
	}
	for (auto& slot : slots)
		if (slot > m_index) --slot;
	if (wxMessageBox("Delete this unassigned entry? This cannot be undone.",
		IsMusic() ? "Delete Track" : "Delete SFX", wxYES_NO | wxNO_DEFAULT | wxICON_WARNING, this) != wxYES)
		return;
	const auto remove = [this](auto pool)
	{
		pool.erase(pool.begin() + m_index);
		m_index = pool.empty() ? NO_SELECTION : std::min(m_index, pool.size() - 1);
		return pool;
	};
	if (IsMusic())
	{
		md->SetMusicTrackPool(remove(md->GetMusicTrackPool()));
		md->SetMusicSlotMap(slots);
	}
	else
	{
		md->SetSfxPool(remove(md->GetSfxPool()));
		md->SetSfxSlotMap(slots);
	}
	RebuildTree();
}

void AudioSequenceEditorFrame::OnExportYaml()
{
	const auto md = m_gd->GetMusicData();
	const auto filename = IsMusic() ? md->GetMusicTrackFileName(m_index) : md->GetSfxFileName(m_index);
	ExportYamlWithDialog(this, IsMusic() ? "Export Track as YAML" : "Export SFX as YAML", filename + ".yaml",
		[&](YAML::Emitter& out)
		{
			if (IsMusic()) Landstalker::EmitMusicTrackYaml(out, md->GetMusicTrackPool()[m_index]);
			else Landstalker::EmitSfxEntryYaml(out, md->GetSfxPool()[m_index]);
		});
}

void AudioSequenceEditorFrame::OnImportYaml()
{
	if (ImportYamlWithDialog(this, IsMusic() ? "Import Track from YAML" : "Import SFX from YAML",
		[this](const YAML::Node& root)
		{
			auto md = m_gd->GetMusicData();
			const auto replace = [this](auto pool, auto entry)
			{
				entry.name = UniqueName(pool, entry.name, m_index);
				pool.at(m_index) = std::move(entry);
				return pool;
			};
			if (IsMusic())
				md->SetMusicTrackPool(replace(md->GetMusicTrackPool(), Landstalker::MusicTrackEntryFromYaml(root)));
			else
				md->SetSfxPool(replace(md->GetSfxPool(), Landstalker::SfxPoolEntryFromYaml(root)));
		}))
		RebuildTree();
}

void AudioSequenceEditorFrame::OnExportMidi()
{
	const auto md = m_gd->GetMusicData();
	const auto& name = IsMusic() ? md->GetMusicTrackPool()[m_index].name : md->GetSfxPool()[m_index].name;
	wxFileDialog fd(this, IsMusic() ? "Export Track as MIDI" : "Export SFX as MIDI", "", name + ".mid",
		"MIDI file (*.mid)|*.mid|All Files (*.*)|*.*", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
	if (fd.ShowModal() != wxID_OK) return;
	if (!HasEntry()) return;
	try
	{
		const auto bytes = IsMusic() ? ExportMusicTrackAsMidi(md->GetMusicTrackPool()[m_index])
		                             : ExportSfxEntryAsMidi(md->GetSfxPool()[m_index]);
		std::ofstream ofs(AudioFilePath(fd.GetPath()), std::ios::binary);
		ofs.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
		ofs.close();
		if (!ofs) throw std::runtime_error("Unable to write to the selected file.");
	}
	catch (const std::exception& e)
	{
		wxMessageBox(wxString::FromUTF8(e.what()), "Export MIDI", wxOK | wxICON_ERROR, this);
	}
}
