#include <2d_maps/IndexedMapImport.h>
#include <gtest/gtest.h>
#include <tileset/IndexedTilesetImport.h>
#include <png.h>
#include <cstdio>
#include <filesystem>
#include <random>

using namespace Landstalker;

namespace
{
class IndexedTileset : public testing::Test
{
protected:
	std::filesystem::path path = std::filesystem::temp_directory_path() /
		("tileset-" + std::to_string(std::random_device{}()) + ".png");

	void TearDown() override
	{
		std::error_code ec;
		std::filesystem::remove(path, ec);
	}

	void WriteSheet(int type, int interlace = PNG_INTERLACE_NONE)
	{
		auto file = std::fopen(path.string().c_str(), "wb");
		ASSERT_NE(file, nullptr);
		auto png = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
		auto info = png_create_info_struct(png);
		png_init_io(png, file);
		const bool indexed = type == PNG_COLOR_TYPE_PALETTE;
		png_set_IHDR(png, info, 8, 8, indexed ? 2 : 8, type, interlace, 0, 0);
		png_color colours[] = {{0,0,0}, {255,255,255}, {255,0,0}, {0,255,0}};
		if (indexed) png_set_PLTE(png, info, colours, 4);
		png_write_info(png, info);
		// Two packed groups of 0,1,2,3, with enough storage for RGBA rows too.
		png_byte row[32] = {0x1B, 0x1B};
		png_bytep rows[8] = {row, row, row, row, row, row, row, row};
		png_write_image(png, rows);
		png_write_end(png, info);
		png_destroy_write_struct(&png, &info);
		std::fclose(file);
	}
};

TEST_F(IndexedTileset, RejectsTrueColourAndGreyscale)
{
	for (int type : {PNG_COLOR_TYPE_RGB, PNG_COLOR_TYPE_RGB_ALPHA, PNG_COLOR_TYPE_GRAY})
	{
		WriteSheet(type);
		auto image = ImageBuffer::ReadIndexedPNG(path.string());
		EXPECT_TRUE(image.ok);
		EXPECT_FALSE(image.indexed);
		EXPECT_TRUE(image.pixels.empty());
	}
}

TEST_F(IndexedTileset, ExpandsPackedPixelsAndPreservesRoomLocksAndMissingEntries)
{
	for (int interlace : {PNG_INTERLACE_NONE, PNG_INTERLACE_ADAM7})
	{
		WriteSheet(PNG_COLOR_TYPE_PALETTE, interlace);
		auto image = ImageBuffer::ReadIndexedPNG(path.string());
		ASSERT_TRUE(image.ok && image.indexed);
		ASSERT_EQ(image.pixels.size(), 64u);
		for (size_t i = 0; i < 64; ++i) EXPECT_EQ(image.pixels[i], i % 4);
		Tileset tiles;
		Palette room("Room", Palette::Type::ROOM);
		const Palette before(room);
		EXPECT_EQ(IndexedTilesetImport::CopyColours(image, tiles, room), 2u);
		EXPECT_EQ(room.getGenesisColour(2), 0x000E);
		EXPECT_EQ(room.getGenesisColour(3), 0x00E0);
		for (int i = 0; i < 16; ++i)
			if (i != 2 && i != 3) EXPECT_EQ(room.getGenesisColour(i), before.getGenesisColour(i));
	}
}

TEST_F(IndexedTileset, TruncatedPixelsFailDecoding)
{
	WriteSheet(PNG_COLOR_TYPE_PALETTE);
	std::filesystem::resize_file(path, std::filesystem::file_size(path) - 16);
	EXPECT_FALSE(ImageBuffer::ReadIndexedPNG(path.string()).ok);
}

TEST_F(IndexedTileset, PreviewAndImportRespectTilesetMapping)
{
	Tileset tiles(8, 8, 2);
	tiles.SetColourIndicies(std::vector<uint8_t>{0, 1, 10, 11});
	Palette hud("HUD", Palette::Type::HUD);
	IndexedTilesetImport::Image image;
	image.palette = {0, 0, 0xFF0000, 0x00FF00, 0x0000FF};
	EXPECT_EQ(IndexedTilesetImport::CopyColours(image, tiles, hud), 2u);
	const auto preview = IndexedTilesetImport::Preview(tiles, hud);
	EXPECT_EQ(preview[2], 0x000E);
	EXPECT_EQ(preview[3], 0x00E0);
	EXPECT_EQ(hud.getGenesisColour(10), preview[2]);
	EXPECT_EQ(hud.getGenesisColour(11), preview[3]);
}
}

namespace
{
ImageBuffer::IndexedImage MakeImage(size_t width, size_t height)
{
	ImageBuffer::IndexedImage image;
	image.ok = image.indexed = true;
	image.width = width;
	image.height = height;
	image.pixels.resize(width * height);
	image.palette.resize(16);
	return image;
}

void CheckReconstruction(const IndexedMapImport::Result& result)
{
	auto imported = result.tiles;
	Tileset tiles(imported.GetBits(false), false, imported.GetTileWidth(), imported.GetTileHeight(),
		static_cast<uint8_t>(imported.GetTileBitDepth()));
	ASSERT_EQ(tiles, imported);
	const auto& image = result.image;
	auto map = result.map;
	std::vector<uint8_t> encoded;
	ASSERT_TRUE(map.GetBits(encoded, map.GetCompression()));
	ASSERT_EQ(encoded.size(), result.encodedSize);
	Tilemap2D decoded;
	ASSERT_EQ(decoded.Open(encoded, map.GetWidth(), map.GetHeight(), map.GetCompression(), map.GetBase()), encoded.size());
	const size_t tw = tiles.GetTileWidth(), th = tiles.GetTileHeight();
	ASSERT_EQ(decoded.GetWidth() * tw, image.width);
	ASSERT_EQ(decoded.GetHeight() * th, image.height);
	for (size_t y = 0; y < decoded.GetHeight(); ++y)
	{
		for (size_t x = 0; x < decoded.GetWidth(); ++x)
		{
			auto ref = decoded.GetTile(x, y);
			ASSERT_LT(ref.GetIndex(), tiles.GetTileCount());
			auto pixels = tiles.GetTile(ref);
			for (size_t i = 0; i < pixels.size(); ++i)
				ASSERT_EQ(pixels[i], image.pixels[(y * th + i / tw) * image.width + x * tw + i % tw]);
		}
	}
}

TEST(IndexedMap, ReusesAllFlipsOfNonSquareTiles)
{
	auto image = MakeImage(40, 4);
	for (int n = 0; n < 5; ++n)
		for (int y = 0; y < 4; ++y)
			for (int x = 0; x < 8; ++x)
				image.pixels[y * 40 + n * 8 + x] = ((n & 1 ? 7 - x : x) + 2 * (n & 2 ? 3 - y : y)) % 16;
	Tilemap2D original(1, 1, 0x100);
	original.SetLeft(4);
	original.SetTop(7);
	for (auto compression : {Tilemap2D::Compression::NONE, Tilemap2D::Compression::RLE, Tilemap2D::Compression::LZ77})
	{
		original.SetCompression(compression);
		auto result = IndexedMapImport::Build(image, original, Tileset(8, 4, 4));
		ASSERT_EQ(result.tiles.GetTileCount(), 1u);
		EXPECT_EQ(result.map.GetBase(), 0x100u);
		EXPECT_EQ(result.map.GetTop(), 7u);
		EXPECT_EQ(result.map.GetLeft(), 4u);
		EXPECT_EQ(result.map.GetCompression(), compression);
		for (int n = 0; n < 5; ++n)
			EXPECT_EQ(result.map.GetTile(n, 0).GetTileValue(), (n % 4) << 11);
		CheckReconstruction(result);
	}
}

TEST(IndexedMap, PadsRightAndBottomIncludingSubTileImages)
{
	for (size_t w : {1, 8, 13})
	{
		auto image = MakeImage(w, 9);
		std::fill(image.pixels.begin(), image.pixels.end(), 3);
		auto result = IndexedMapImport::Build(image, Tilemap2D(), Tileset());
		EXPECT_EQ(result.image.width, w > 8 ? 16u : 8u);
		EXPECT_EQ(result.image.height, 16u);
		for (size_t y = 0; y < 16; ++y)
			for (size_t x = 0; x < result.image.width; ++x)
				EXPECT_EQ(result.image.pixels[y * result.image.width + x], x < w && y < 9 ? 3 : 0);
		CheckReconstruction(result);
	}
	auto small = IndexedMapImport::Build(MakeImage(1, 1), Tilemap2D(), Tileset());
	EXPECT_EQ(small.tiles.GetTileCount(), 1u);
	CheckReconstruction(small);
}

TEST(IndexedMap, ChoosesSmallerRleEncodingAndRemapsCells)
{
	const std::vector<uint8_t> ids{0,1,2,2,1,2,2,0,0};
	auto image = MakeImage(24, 24);
	Tilemap2D first(3, 3, 0x100);
	first.SetCompression(Tilemap2D::Compression::RLE);
	for (size_t i = 0; i < ids.size(); ++i)
	{
		first.SetTile(Tile(ids[i]), i % 3, i / 3);
		for (size_t y = 0; y < 8; ++y)
			std::fill_n(image.pixels.begin() + (i / 3 * 8 + y) * 24 + i % 3 * 8, 8, ids[i]);
	}
	auto result = IndexedMapImport::Build(image, first, Tileset());
	std::vector<uint8_t> bytes;
	ASSERT_TRUE(first.GetBits(bytes, first.GetCompression()));
	EXPECT_LT(result.encodedSize, bytes.size());
	EXPECT_EQ(result.tiles.GetTileCount(), 3u);
	CheckReconstruction(result);
}

TEST(IndexedMap, LimitsApplyToUniqueTilesNotCellCount)
{
	auto image = MakeImage(41 * 8, 25 * 8);
	auto repeated = IndexedMapImport::Build(image, Tilemap2D(), Tileset());
	EXPECT_EQ(repeated.tiles.GetTileCount(), 1u);
	EXPECT_EQ(repeated.map.GetTile(40, 24).GetTileValue(), 0);
	CheckReconstruction(repeated);
	for (int i = 0; i < 1025; ++i)
	{
		const int pos = (i / 41 * 8) * image.width + i % 41 * 8;
		image.pixels[pos] = 15;
		image.pixels[pos + 1] = i & 15;
		image.pixels[pos + 2] = (i >> 4) & 15;
		image.pixels[pos + 3] = (i >> 8) & 15;
	}
	EXPECT_THROW(IndexedMapImport::Build(image, Tilemap2D(), Tileset()), std::runtime_error);
}

TEST(IndexedMap, MixedTilesRoundTripWithFlipsAndPadding)
{
	auto image = MakeImage(127, 63);
	std::mt19937 random(1234);
	for (auto& pixel : image.pixels) pixel = static_cast<uint8_t>(random() % 16);
	for (size_t y = 0; y < image.height; ++y)
		for (size_t x = 8; x < 96; ++x)
			image.pixels[y * image.width + x] = image.pixels[y * image.width + (7 - x % 8)];
	for (auto compression : {Tilemap2D::Compression::RLE, Tilemap2D::Compression::LZ77})
	{
		Tilemap2D map(1, 1, 0x100);
		map.SetCompression(compression);
		auto result = IndexedMapImport::Build(image, map, Tileset());
		EXPECT_EQ(result.tiles.GetTileCount(), 40u);
		CheckReconstruction(result);
	}
}

TEST(IndexedMap, RejectsInvalidOrUnrepresentableInput)
{
	auto image = MakeImage(9, 9);
	image.indexed = false;
	EXPECT_THROW(IndexedMapImport::Build(image, Tilemap2D(), Tileset()), std::runtime_error);
	image.indexed = true;
	image.pixels.back() = 4;
	EXPECT_THROW(IndexedMapImport::Build(image, Tilemap2D(), Tileset(8, 8, 2)), std::runtime_error);
	EXPECT_THROW(IndexedMapImport::Build(image, Tilemap2D(1, 1, 0x7ff), Tileset()), std::runtime_error);
	image.pixels.pop_back();
	EXPECT_THROW(IndexedMapImport::Build(image, Tilemap2D(), Tileset()), std::runtime_error);
	Tilemap2D map;
	map.SetCompression(Tilemap2D::Compression::LZ77);
	EXPECT_THROW(IndexedMapImport::Build(MakeImage(255 * 8 + 1, 1), map, Tileset()), std::runtime_error);
}

TEST(IndexedMap, PreviewLimitsUseBothTileDimensions)
{
	const Tileset tiles(8, 4, 4);
	EXPECT_TRUE(IndexedMapImport::FitsPreview(512, 1024, tiles));
	EXPECT_FALSE(IndexedMapImport::FitsPreview(513, 1024, tiles));
	EXPECT_TRUE(IndexedMapImport::FitsPreview(4095, 1, tiles));
	EXPECT_FALSE(IndexedMapImport::FitsPreview(4096, 1, tiles));
	EXPECT_FALSE(IndexedMapImport::FitsPreview(1, 8192, tiles));
	EXPECT_FALSE(IndexedMapImport::FitsPreview(1, 0, tiles));
	EXPECT_FALSE(IndexedMapImport::FitsPreview(static_cast<size_t>(-1), 1, tiles));
}
}
