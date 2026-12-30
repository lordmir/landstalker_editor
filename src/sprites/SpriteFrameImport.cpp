#include <sprites/SpriteFrameImport.h>

#include <sstream>
#include <stdexcept>

namespace SpriteFrameImport
{
using Landstalker::SpriteFrame;

static void Validate(const SpriteFrame& frame)
{
	const auto& subs = frame.GetSubSprites();
	if (subs.empty() || subs.size() > Landstalker::SpriteFrame::MAX_SUBSPRITES)
		throw std::runtime_error("Invalid subsprite count.");
	for (const auto& sub : subs)
		if (sub.x < -128 || sub.y < -128 || sub.x % 8 || sub.y % 8 ||
		    sub.w < 1 || sub.w > 4 || sub.h < 1 || sub.h > 4 ||
		    sub.x > 128 - 8 * static_cast<int>(sub.w) || sub.y > 128 - 8 * static_cast<int>(sub.h))
			throw std::runtime_error("Subsprites must fit the canvas and align to the 8-pixel grid.");
}

SpriteFrame ReadFrame(const std::vector<uint8_t>& bytes)
{
	// Check the header before the decoder allocates tile storage for each piece.
	for (size_t i = 0; ; ++i)
	{
		if (i >= SpriteFrame::MAX_SUBSPRITES || bytes.size() < 2 * (i + 1))
			throw std::runtime_error("Invalid sprite frame header.");
		if (bytes[2 * i + 1] & 0x80) break;
	}
	SpriteFrame frame;
	if (frame.SetBits(bytes) != bytes.size()) throw std::runtime_error("Unexpected data after sprite frame.");
	Validate(frame);
	return frame;
}

SpriteFrame ReadTiles(const SpriteFrame& source, const std::vector<uint8_t>& bytes)
{
	if (bytes.empty() || bytes.size() != 32 * source.GetTileCount())
		throw std::runtime_error("Expected 32 bytes per tile in the current frame.");
	SpriteFrame frame(source);
	frame.GetTileset()->SetBits(bytes, false);
	return frame;
}

SpriteFrame ReadMap(const SpriteFrame& source, std::istream& fs)
{
	std::string row;
	if (!std::getline(fs, row) || (row != "0" && row != "1" && row != "0\r" && row != "1\r"))
		throw std::runtime_error("Expected a 0 or 1 compression flag on the first line.");
	const bool compressed = row[0] == '1';
	std::vector<Landstalker::SpriteFrame::SubSprite> subs;
	while (std::getline(fs, row))
	{
		std::istringstream ss(row);
		int x, y, w, h;
		char a, b, c;
		if (!(ss >> x >> a >> y >> b >> w >> c >> h) || a != ',' || b != ',' || c != ',' ||
		    !(ss >> std::ws).eof() || w < 1 || w > 4 || h < 1 || h > 4 ||
		    subs.size() >= Landstalker::SpriteFrame::MAX_SUBSPRITES)
			throw std::runtime_error("Invalid sprite map on line " + std::to_string(subs.size() + 2));
		subs.emplace_back(x, y, w, h);
	}
	if (fs.bad() || subs.empty()) throw std::runtime_error("Missing or unreadable sprite map.");
	Landstalker::SpriteFrame frame(source);
	frame.SetCompressed(compressed);
	frame.SetSubSprites(subs);
	Validate(frame);
	return frame;
}
}
