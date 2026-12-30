#pragma once

#include <istream>
#include <landstalker/sprites/SpriteFrame.h>

namespace SpriteFrameImport
{
Landstalker::SpriteFrame ReadFrame(const std::vector<uint8_t>& bytes);
Landstalker::SpriteFrame ReadTiles(const Landstalker::SpriteFrame& source, const std::vector<uint8_t>& bytes);
Landstalker::SpriteFrame ReadMap(const Landstalker::SpriteFrame& source, std::istream& input);
}
