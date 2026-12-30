#pragma once

#include <landstalker/3d_maps/Tilemap3D.h>

// Tilemap and heightmap edits have separate histories, even though the two
// grids share a Tilemap3D. Never replace the other grid on undo or redo.
namespace RoomMapHistory {

inline void RestoreHeightmap(Landstalker::Tilemap3D& map, const Landstalker::Tilemap3D& snapshot)
{
    map.ResizeHeightmap(snapshot.GetHeightmapWidth(), snapshot.GetHeightmapHeight());
    map.SetLeft(snapshot.GetLeft());
    map.SetTop(snapshot.GetTop());
    for (int y = 0; y < snapshot.GetHeightmapHeight(); ++y) {
        for (int x = 0; x < snapshot.GetHeightmapWidth(); ++x) {
            map.SetHeightmapCell({x, y}, snapshot.GetHeightmapCell({x, y}));
        }
    }
}

inline void RestoreTilemap(Landstalker::Tilemap3D& map, const Landstalker::Tilemap3D& snapshot)
{
    using Layer = Landstalker::Tilemap3D::Layer;
    map.Resize(snapshot.GetWidth(), snapshot.GetHeight());
    for (auto layer : {Layer::BG, Layer::FG}) {
        for (int i = 0; i < snapshot.GetWidth() * snapshot.GetHeight(); ++i) {
            map.SetBlock(snapshot.GetBlock(i, layer).value, i, layer);
        }
    }
}

}
