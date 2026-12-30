#pragma once

#include <array>
#include <cstdint>
#include <utility>
#include <vector>
#include <landstalker/3d_maps/Tilemap3D.h>

namespace HeightmapEditing {

// Each cell packs restrictions, elevation and type into a single word.
inline uint16_t ReplaceFields(uint16_t original, uint16_t value, uint16_t mask) {
    return static_cast<uint16_t>((original & ~mask) | (value & mask));
}

inline std::vector<std::pair<int, int>> FloodFillCells(
    const Landstalker::Tilemap3D& map, int x, int y, uint16_t replacement) {
    std::vector<std::pair<int, int>> cells;
    if (x < 0 || y < 0 || x >= map.GetHeightmapWidth() || y >= map.GetHeightmapHeight()) {
        return cells;
    }

    uint16_t target = map.GetHeightmapCell({x, y});
    if (target == replacement) return cells;
    const int width = map.GetHeightmapWidth(), height = map.GetHeightmapHeight();
    std::vector<bool> visited(width * height);
    cells.emplace_back(x, y);
    visited[y * width + x] = true;
    static constexpr std::array<std::pair<int, int>, 4> neighbors = {{
        {-1, 0}, {1, 0}, {0, -1}, {0, 1}
    }};
    for (std::size_t i = 0; i < cells.size(); ++i) {
        const auto cell = cells[i];
        for (const auto& [dx, dy] : neighbors) {
            const int nx = cell.first + dx, ny = cell.second + dy;
            if (nx < 0 || ny < 0 || nx >= width || ny >= height) continue;
            const int index = ny * width + nx;
            if (visited[index]) continue;
            visited[index] = true;
            if (map.GetHeightmapCell({nx, ny}) == target) cells.emplace_back(nx, ny);
        }
    }

    return cells;
}

} // namespace HeightmapEditing
