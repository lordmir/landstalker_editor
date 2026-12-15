#ifndef _EDITOR_SOUND_EVENT_FORMAT_H_
#define _EDITOR_SOUND_EVENT_FORMAT_H_

#include <cstddef>
#include <vector>

#include <wx/string.h>

#include <landstalker/audio/SoundEventFormat.h>

// Human-readable formatting for MusicData::SoundEvent. The event and channel kinds themselves, and
// classifying events into them, live in liblandstalker (landstalker/audio/SoundEventFormat.h).
using Landstalker::SoundEventChannelKind;
using Landstalker::SoundEventInsertKind;
using Landstalker::MUSIC_NOTE_NAMES;
using Landstalker::MusicChannelKind;
using Landstalker::SfxOverlayChannelKind;
using Landstalker::MakeDefaultSoundEvent;
using Landstalker::ClassifySoundEvent;

// A short description of one event - a note/rest name and duration, or a command's name and
// operand, interpreted for the given channel kind (e.g. FDh is "Volume" on an FM channel but
// "Envelope/Volume" on a PSG channel). Commands a channel doesn't actually understand (skipped as
// a 2-byte no-op by the real driver) are still shown, labelled generically.
wxString DescribeSoundEvent(SoundEventChannelKind kind, const Landstalker::MusicData::SoundEvent& event);

// A short label for an insert-menu entry, e.g. "Note", "Begin Loop".
wxString SoundEventInsertKindLabel(SoundEventInsertKind kind);
// The non-loop, non-end/jump items, in menu order.
std::vector<SoundEventInsertKind> TopLevelInsertKinds();
// The F8h loop sub-commands, in menu order (shown as a "Loop" submenu).
std::vector<SoundEventInsertKind> LoopInsertKinds();
// The FFh end/chain/jump variants, in menu order (shown as an "End / Jump" submenu).
std::vector<SoundEventInsertKind> EndInsertKinds();

#endif // _EDITOR_SOUND_EVENT_FORMAT_H_
