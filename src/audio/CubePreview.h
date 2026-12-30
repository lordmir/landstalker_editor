#ifndef _CUBE_PREVIEW_H_
#define _CUBE_PREVIEW_H_

#include <audio/AudioSequenceKind.h>

#include <cstddef>
#include <memory>
#include <span>
#include <cube_audio_driver/Driver.h>

namespace Landstalker { class GameData; class MusicData; }

namespace CubePreview
{
constexpr int RATE = 48000;
using Kind = AudioSequenceKind;
using Driver = std::unique_ptr<CubeDriver, decltype(&Cube_Destroy)>;

// The returned driver owns its data and can be rendered independently of the editor.
Driver Prepare(const Landstalker::GameData& game, Kind kind, std::size_t index);
enum class Parameter { Envelope, PitchEffect };
Driver PrepareParameter(const Landstalker::MusicData& music, Parameter parameter, std::size_t index);
Driver PrepareInstrument(const Landstalker::MusicData& music, std::size_t index);
Driver PrepareSample(const Landstalker::MusicData& music, std::span<const uint8_t> pcm, uint8_t delay);
}

#endif // _CUBE_PREVIEW_H_
