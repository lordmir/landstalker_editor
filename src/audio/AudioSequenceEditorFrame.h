#pragma once

#include <array>
#include <memory>

#include <audio/AudioSequenceKind.h>
#include <audio/SoundEventListColumn.h>
#include <main/EditorFrame.h>

class AudioTransport;
class wxBoxSizer;
class wxFlexGridSizer;
class wxScrolledWindow;
class wxSpinCtrl;
class wxStaticBox;
class wxStaticText;
class wxTextCtrl;

// Both navigation branches edit event streams in the same view. Pool indices are
// local to each branch. Bank Mapping owns the assignment of playable slots.
class AudioSequenceEditorFrame final : public EditorFrame
{
public:
    using Kind = AudioSequenceKind;
    AudioSequenceEditorFrame(wxWindow* parent, ImageList* imglst);
    bool Open(Kind kind, std::size_t index);
    void SetGameData(std::shared_ptr<Landstalker::GameData> gd) override;
    void ClearGameData() override;
    void CommitPendingEdits() override;

private:
    using EventStream = Landstalker::MusicData::EventStream;
    bool IsMusic() const { return m_kind == Kind::Music; }
    bool HasEntry() const;
    void BuildUI();
    void LoadDetail();
    void RefreshSizeLabel();
    void RefreshChannelLists();
    void OnCharHook(wxKeyEvent& evt);
    void InitMenu(wxMenuBar& menu, ImageList& ilist) const override;
    void RefreshMenu() const;
    void OnMenuClick(wxMenuEvent& evt) override;
    void AddEntry();
    void DeleteEntry();
    void RebuildTree();
    void OnExportYaml();
    void OnImportYaml();
    void OnExportMidi();

    EventStream GetChannelEvents(std::size_t channel) const;
    bool SetChannelEvents(std::size_t channel, const EventStream& events);

    Kind m_kind = Kind::Music;
    static constexpr std::size_t NO_SELECTION = static_cast<std::size_t>(-1);
    std::size_t m_index = NO_SELECTION;
    bool m_populating = false;
    std::size_t m_visible_channels = 0;

    AudioTransport* m_transport = nullptr;
    wxScrolledWindow* m_panel = nullptr;
    wxStaticBox* m_channel_box = nullptr;
    wxStaticBox* m_detail_box = nullptr;
    wxStaticText* m_index_label = nullptr;
    wxTextCtrl* m_name_ctrl = nullptr;
    wxSpinCtrl* m_tempo_ctrl = nullptr;
    wxStaticText* m_tempo_hz_label = nullptr;
    wxSpinCtrl* m_autofade_ctrl = nullptr;
    wxSpinCtrl* m_type_ctrl = nullptr;
    wxStaticText* m_type_note = nullptr;
    wxStaticText* m_usage_label = nullptr;
    wxStaticText* m_size_label = nullptr;
    wxFlexGridSizer* m_music_fields = nullptr;
    wxFlexGridSizer* m_sfx_fields = nullptr;
    wxBoxSizer* m_channels_sizer = nullptr;
    std::array<std::unique_ptr<SoundEventListColumn>, Landstalker::MusicData::MUSIC_CHANNEL_COUNT> m_columns;
};
