#ifndef LANDSTALKER_CUBE_PREVIEW_H
#define LANDSTALKER_CUBE_PREVIEW_H

#include <cstddef>
#include <memory>
#include <span>
#include <cube_audio_driver/Driver.h>

namespace Landstalker { class GameData; class MusicData; }

namespace CubePreview
{
constexpr int RATE = 48000;
enum class Kind { Music, Sfx };
using Driver = std::unique_ptr<CubeDriver, decltype(&Cube_Destroy)>;

// The returned driver owns its data and can be rendered independently of the editor.
Driver Prepare(const Landstalker::GameData& game, Kind kind, std::size_t index);
Driver PrepareSample(const Landstalker::MusicData& music, std::span<const uint8_t> pcm, uint8_t delay);
}

#endif
