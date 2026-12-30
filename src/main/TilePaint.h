#pragma once

#include <wx/wx.h>
#include <wx/rawbmp.h>
#ifdef __WXGTK3__
#include <cairo.h>
#include <cmath>
#endif

namespace TilePaint
{
inline wxRegion UpdateRegion(wxWindow& window)
{
	wxRegion region = window.GetUpdateRegion();
#ifdef __WXGTK3__
	// wxGTK3 exposes only cairo_clip_extents() as the update region. Read the
	// separate rectangles before PrepareDC translates to scrolled coordinates.
	if (auto context = window.GTKPaintContext())
	{
		auto clip = cairo_copy_clip_rectangle_list(context);
		if (clip->status == CAIRO_STATUS_SUCCESS && clip->num_rectangles > 1)
		{
			region.Clear();
			for (int i = 0; i < clip->num_rectangles; ++i)
			{
				const auto& r = clip->rectangles[i];
				const int x = std::floor(r.x), y = std::floor(r.y);
				region.Union(x, y, std::ceil(r.x + r.width) - x, std::ceil(r.y + r.height) - y);
			}
		}
		cairo_rectangle_list_destroy(clip);
	}
#endif
	return region;
}

// Write a native-resolution tile into an existing bitmap, replacing transparent
// pixels as well as opaque ones. The source image is borrowed from ImageBufferWx.
inline void CopyPixels(wxAlphaPixelData& data, const wxImage& img, int x0, int y0)
{
	const int width = img.GetWidth(), height = img.GetHeight();
	const unsigned char* rgb = img.GetData();
	const unsigned char* alpha = img.GetAlpha();
	wxAlphaPixelData::Iterator p(data);
	for (int y = 0; y < height; ++y)
	{
		p.MoveTo(data, x0, y0 + y);
		for (int x = 0; x < width; ++x)
		{
			const int i = x + y * width;
			const unsigned char a = alpha ? alpha[i] : 0xFF;
			// The bitmap stores premultiplied alpha, as AlphaBlend expects.
			p.Red() = (rgb[i * 3] * a) / 255;
			p.Green() = (rgb[i * 3 + 1] * a) / 255;
			p.Blue() = (rgb[i * 3 + 2] * a) / 255;
			p.Alpha() = a;
			++p;
		}
	}
}
}
