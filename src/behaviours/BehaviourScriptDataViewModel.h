#ifndef _BEHAVIOUR_SCRIPT_DATA_VIEW_MODEL_H_
#define _BEHAVIOUR_SCRIPT_DATA_VIEW_MODEL_H_

#include <functional>
#include <string>
#include <vector>

#include <misc/BaseDataViewModel.h>
#include <landstalker/main/GameData.h>
#include <landstalker/behaviours/Behaviours.h>

class BehaviourScriptDataViewModel : public BaseDataViewModel
{
public:
    BehaviourScriptDataViewModel(std::shared_ptr<Landstalker::GameData> gd, int script_id);

    virtual void Initialise() override;

    // Pushes the working copy back into SpriteData - called after every mutation, so the
    // control has "live" commit semantics like the Main Script Editor (no separate Save step).
    virtual void CommitData() override;

    virtual unsigned int GetColumnCount() const override;

    virtual unsigned int GetRowCount() const override;

    virtual wxString GetColumnHeader(unsigned int col) const override;

    virtual wxArrayString GetColumnChoices(unsigned int col) const override;

    virtual wxString GetColumnType(unsigned int col) const override;

    virtual void GetValueByRow(wxVariant& variant, unsigned int row, unsigned int col) const override;

    virtual bool GetAttrByRow(unsigned int row, unsigned int col, wxDataViewItemAttr& attr) const override;

    virtual bool SetValueByRow(const wxVariant& variant, unsigned int row, unsigned int col) override;

    virtual bool DeleteRow(unsigned int row) override;

    virtual bool AddRow(unsigned int row) override;

    virtual bool SwapRows(unsigned int r1, unsigned int r2) override;

    virtual void InitControl(wxDataViewCtrl* ctrl) const override;

    // The command at a row, or nullptr if out of range - for read-only inspection (e.g. resolving a
    // cutscene reference to open its handler).
    const Landstalker::Behaviours::Command* GetCommand(unsigned int row) const;

    // True if the game runs past the script's last command into the next script's bytes
    // (Behaviours::FallsThrough), e.g. an empty script or one without a terminating command.
    bool FallsThrough() const;

    // Called after every change to the commands (edit, insert, delete, move).
    void SetChangeHandler(std::function<void()> handler);

    // Why the script could not be loaded or stored (empty if it could): SpriteData refuses an
    // id outside 0-1023, which the editor must not let escape into a wx event handler.
    const std::string& GetError() const;

    // Why the script as it stands cannot be saved (asm or ROM), or "" if it can - see
    // CheckScript(). The editor stores mid-edit invalid scripts (e.g. a goto whose target was
    // just deleted), so this tells the user what to fix before saving.
    std::string GetProblem() const;

    // The number of sequences in the input playback table (PlaybackInput's InputScript is
    // 0 .. this - 1), or -1 without game data.
    int GetInputSequenceCount() const;

    // Why cmds cannot be saved as script id: what Behaviours::Pack refuses (an invalid command,
    // a dangling goto, more than MAX_SCRIPT_BYTES bytes, a goto too far away), a sprite slot the
    // game lacks (GAME_SPRITE_SLOTS) and, given gd, a PlaybackInput of a sequence the input
    // playback table lacks. "" if they can be saved.
    static std::string CheckScript(const std::shared_ptr<Landstalker::GameData>& gd, int id,
        const std::vector<Landstalker::Behaviours::Command>& cmds);
    // Throws what saving scripts (all of them, ids 0 .. MAX_SCRIPTS - 1) as asm or ROM would:
    // SpriteData's write back (PackBehaviours) and its wording. Given gd, that also refuses
    // scripts that couldn't be read (SpriteData::GetScriptsError) and PlaybackInput sequences
    // the input playback table lacks.
    static void CheckWriteBack(const std::shared_ptr<Landstalker::GameData>& gd, const Landstalker::Behaviours::ScriptMap& scripts);
    // The game's sprite table has 15 slots after the player's (Sprite1 .. Sprite15): a SPRITE_SLOT
    // of this or more is a valid command (an engine's room may have more entities) that SpriteData
    // refuses to write back into the game.
    static constexpr int GAME_SPRITE_SLOTS = 15;
    static int GetInputSequenceCount(const std::shared_ptr<Landstalker::GameData>& gd);

    // True if name looks like a canonical script name (Behaviour followed by digits) other than
    // script id's own: as a display name it would pass for another script.
    static bool IsOtherScriptName(int id, const std::wstring& name);

private:
    void NotifyChanged();
    void RemapTargets(const std::function<int(int)>& map, std::vector<unsigned int>* changed = nullptr);

    std::shared_ptr<Landstalker::GameData> m_gd;
    int m_script_id;

    // Working copy of the script's command list; every mutation writes it straight back via
    // CommitData(), so this never diverges from SpriteData outside a single mutation call.
    std::vector<Landstalker::Behaviours::Command> m_commands;
    mutable std::vector<wxString> m_row_yaml;
    std::function<void()> m_change_handler;
    std::string m_error;
};

#endif // _BEHAVIOUR_SCRIPT_DATA_VIEW_MODEL_H_
