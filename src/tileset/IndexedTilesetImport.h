#ifndef _INDEXED_TILESET_IMPORT_H_
#define _INDEXED_TILESET_IMPORT_H_

#include <landstalker/main/ImageBuffer.h>
#include <landstalker/tileset/Tileset.h>
#include <algorithm>
#include <array>

namespace IndexedTilesetImport
{
using Image = Landstalker::ImageBuffer::IndexedImage;
using Colours = std::array<uint16_t, 16>;

// The PNG stores local pixel indices. Fonts and other low-depth tilesets can
// map those indices to non-contiguous slots in a hardware palette.
inline unsigned CopyColours(const Image& image, const Landstalker::Tileset& tiles, Landstalker::Palette& palette)
{
	const auto mapping = tiles.GetColourIndicies();
	const auto count = std::min(image.palette.size(), size_t{1} << tiles.GetTileBitDepth());
	unsigned copied = 0;
	for (size_t i = 0; i < count; ++i)
	{
		const auto slot = mapping.empty() ? static_cast<uint8_t>(i) : mapping.at(i);
		if (!palette.ColourEditable(slot)) continue;
		Landstalker::Palette::Colour colour;
		colour.FromRGB(image.palette[i]);
		palette.setGenesisColour(slot, colour.GetGenesis());
		++copied;
	}
	return copied;
}

inline Colours Preview(const Landstalker::Tileset& tiles, const Landstalker::Palette& palette)
{
	Colours result{};
	const auto mapping = tiles.GetColourIndicies();
	for (uint8_t i = 0; i < result.size(); ++i)
	{
		if (!mapping.empty() && i >= mapping.size()) break;
		const auto slot = mapping.empty() ? i : mapping[i];
		if (palette.ColourInRange(slot)) result[i] = palette.getGenesisColour(slot);
	}
	return result;
}
}

#endif // _INDEXED_TILESET_IMPORT_H_
