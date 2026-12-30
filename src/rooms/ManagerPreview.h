#pragma once

#include <algorithm>
#include <main/ImageBufferWx.h>
#include <rooms/RoomRenderAssets.h>

namespace ManagerPreview
{
inline wxBitmap Fit(wxImage image, const wxSize& size)
{
	if (!image.IsOk())
	{
		return wxNullBitmap;
	}
	const double scale = std::min({ 1.0,
		static_cast<double>(size.x) / image.GetWidth(),
		static_cast<double>(size.y) / image.GetHeight() });
	if (scale < 1.0)
	{
		image.Rescale(std::max(1, static_cast<int>(image.GetWidth() * scale)),
			std::max(1, static_cast<int>(image.GetHeight() * scale)), wxIMAGE_QUALITY_NORMAL);
	}
	wxImage canvas(size.x, size.y, true);
	canvas.Paste(image, (size.x - image.GetWidth()) / 2, (size.y - image.GetHeight()) / 2);
	return wxBitmap(canvas);
}

inline wxBitmap RenderRoom(const Landstalker::RoomData& data, uint16_t roomnum, const wxSize& size)
{
	if (roomnum >= data.GetRoomCount())
	{
		return wxNullBitmap;
	}
	const auto room = data.GetRoom(roomnum);
	const auto& maps = data.GetMaps();
	const auto it = maps.find(room->map);
	if (it == maps.end() || !it->second || !it->second->GetData())
	{
		return wxNullBitmap;
	}
	const auto map = it->second->GetData();
	const RoomRenderAssets assets(data, *room);
	const auto blocks = assets.CombinedBlocks();
	if (!blocks || !map->GetPixelWidth() || !map->GetPixelHeight())
	{
		return wxNullBitmap;
	}
	ImageBufferWx buffer(map->GetPixelWidth(), map->GetPixelHeight());
	for (auto layer : { Landstalker::Tilemap3D::Layer::BG, Landstalker::Tilemap3D::Layer::FG })
	{
		buffer.Insert3DMapLayer(0, 0, 0, layer, map, assets.tileset->GetData(), blocks);
	}
	return Fit(buffer.MakeImage({ assets.palette->GetData() }), size);
}
}
