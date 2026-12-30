#include <2d_maps/IndexedMapImport.h>

#include <algorithm>
#include <map>
#include <numeric>
#include <stdexcept>

namespace IndexedMapImport
{
using namespace Landstalker;

namespace
{
using Pixels = std::vector<uint8_t>;
using Order = std::vector<uint16_t>;

// Each candidate lists old tile IDs in the proposed storage order. Only the
// index changes when remapping a cell, so its flip attributes stay intact.
void PickOrder(Result& result, const std::vector<Tile>& cells, const std::vector<size_t>& frequency)
{
	const size_t width = result.map.GetWidth();
	Order first(frequency.size());
	std::iota(first.begin(), first.end(), 0);
	Order best;
	auto measure = [&](const Order& order)
	{
		if (order == best) return;
		Order index(order.size());
		for (size_t n = 0; n < order.size(); ++n) index[order[n]] = static_cast<uint16_t>(n);
		auto candidate = result.map;
		for (size_t i = 0; i < cells.size(); ++i)
		{
			auto tile = cells[i];
			tile.SetIndex(index[tile.GetIndex()]);
			candidate.SetTile(tile, i % width, i / width);
		}
		Pixels bytes;
		if (!candidate.GetBits(bytes, candidate.GetCompression()))
			throw std::runtime_error("The imported tilemap cannot be encoded.");
		if (best.empty() || bytes.size() < result.encodedSize)
		{
			best = order;
			result.encodedSize = bytes.size();
			result.map = std::move(candidate);
		}
	};

	// First use favours incrementing RLE commands. Repeated patterns can
	// compress better with frequent tiles grouped or with a different scan order.
	measure(first);
	if (result.map.GetCompression() == Tilemap2D::Compression::NONE || first.size() < 2) return;

	Order frequent = first;
	std::stable_sort(frequent.begin(), frequent.end(),
		[&](uint16_t a, uint16_t b) { return frequency[a] > frequency[b]; });
	measure(frequent);

	Order columns;
	std::vector<bool> seen(first.size());
	for (size_t x = 0; x < width; ++x)
	{
		for (size_t i = x; i < cells.size(); i += width)
		{
			const auto id = cells[i].GetIndex();
			if (!seen[id]) columns.push_back(id);
			seen[id] = true;
		}
	}
	if (columns != first && columns != frequent) measure(columns);

	if (best != first)
	{
		auto original = result.tiles;
		for (size_t i = 0; i < best.size(); ++i)
			result.tiles.GetTilePixels(static_cast<int>(i)) = std::move(original.GetTilePixels(best[i]));
	}
}
}

bool FitsPreview(size_t width, size_t height, const Tileset& tiles)
{
	const size_t tw = tiles.GetTileWidth(), th = tiles.GetTileHeight();
	return width && height && tw && th && width <= 32767 / tw && height <= 32767 / th &&
	       width * tw <= 16777216 / (height * th);
}

Result Build(ImageBuffer::IndexedImage image, const Tilemap2D& original, const Tileset& tiles)
{
	const size_t tw = tiles.GetTileWidth(), th = tiles.GetTileHeight();
	const auto depth = tiles.GetTileBitDepth();
	if (!image.ok || !image.indexed || image.palette.empty() || !image.width || !image.height ||
	    image.pixels.size() / image.width != image.height || image.pixels.size() % image.width)
		throw std::runtime_error("Choose a valid indexed PNG with a colour palette.");
	if (!tw || !th || (depth != 1 && depth != 2 && depth != 4))
		throw std::runtime_error("Unsupported tile geometry or bit depth.");
	const auto highest = *std::max_element(image.pixels.begin(), image.pixels.end());
	if (highest >= image.palette.size() || highest >= (1u << depth))
		throw std::runtime_error("The image uses a colour index outside the PNG palette or tileset bit depth.");

	const size_t width = 1 + (image.width - 1) / tw;
	const size_t height = 1 + (image.height - 1) / th;
	if (original.GetCompression() != Tilemap2D::Compression::NONE && (width > 255 || height > 255))
		throw std::runtime_error("Compressed tilemaps can be at most 255 tiles wide and 255 tiles high.");
	// The editor renders one native-resolution bitmap for the entire map.
	if (!FitsPreview(width, height, tiles))
		throw std::runtime_error("The padded image is too large for the map preview.");

	if (width * tw != image.width || height * th != image.height)
	{
		Pixels padded(width * tw * height * th, 0);
		for (size_t y = 0; y < image.height; ++y)
			std::copy_n(image.pixels.begin() + y * image.width, image.width, padded.begin() + y * width * tw);
		image.width = width * tw;
		image.height = height * th;
		image.pixels = std::move(padded);
	}

	Result result{std::move(image), Tilemap2D(width, height, original.GetBase()), tiles};
	result.map.SetCompression(original.GetCompression());
	result.map.SetLeft(original.GetLeft());
	result.map.SetTop(original.GetTop());
	result.tiles.Clear();

	std::map<Pixels, Tile> lookup;
	std::vector<Tile> cells;
	std::vector<size_t> frequency;
	cells.reserve(width * height);
	Pixels pixels(tw * th);
	for (size_t y = 0; y < height; ++y)
	{
		for (size_t x = 0; x < width; ++x)
		{
			for (size_t row = 0; row < th; ++row)
			{
				const size_t start = (y * th + row) * result.image.width + x * tw;
				std::copy_n(result.image.pixels.begin() + start, tw, pixels.begin() + row * tw);
			}
			auto found = lookup.find(pixels);
			if (found == lookup.end())
			{
				const size_t id = frequency.size();
				if (id >= 1024 || original.GetBase() + id > 0x7FF)
					throw std::runtime_error("Too many unique tiles for this tileset or tilemap base.");
				result.tiles.Resize(static_cast<int>(id + 1));
				result.tiles.GetTilePixels(static_cast<int>(id)) = pixels;
				frequency.push_back(0);
				// Use the renderer's own transforms. Insert unflipped first so
				// symmetric tiles never acquire unnecessary flip flags.
				for (int flags = 0; flags < 4; ++flags)
				{
					Tile ref(TileAttributes(flags & 1, flags & 2, false), static_cast<uint16_t>(id));
					auto entry = lookup.emplace(result.tiles.GetTile(ref), ref);
					if (flags == 0) found = entry.first;
				}
			}
			cells.push_back(found->second);
			++frequency[found->second.GetIndex()];
		}
	}
	if (tiles.GetCompressed() && result.tiles.GetTilesetUncompressedSizeBytes() > 65536)
		throw std::runtime_error("The unique tiles exceed the 64 KiB decompressed tileset limit.");
	PickOrder(result, cells, frequency);
	return result;
}
}
