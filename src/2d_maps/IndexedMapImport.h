#ifndef _INDEXED_MAP_IMPORT_H_
#define _INDEXED_MAP_IMPORT_H_

#include <landstalker/main/ImageBuffer.h>

namespace IndexedMapImport
{
// A complete, detached import. The preview and the committed map use the same padded pixels.
struct Result
{
	Landstalker::ImageBuffer::IndexedImage image;
	Landstalker::Tilemap2D map;
	Landstalker::Tileset tiles;
	size_t encodedSize = 0;
};

// All map input paths share the same native-resolution bitmap limits.
bool FitsPreview(size_t width, size_t height, const Landstalker::Tileset& tiles);

Result Build(Landstalker::ImageBuffer::IndexedImage image, const Landstalker::Tilemap2D& original,
	const Landstalker::Tileset& tiles);
}

#endif // _INDEXED_MAP_IMPORT_H_
