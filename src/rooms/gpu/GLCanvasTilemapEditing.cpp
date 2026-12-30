#include <rooms/gpu/GLCanvas.h>
#include <rooms/gpu/HeightmapEditing.h>
#include <rooms/gpu/RoomProjection.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>
#include <utility>
#include <vector>

using namespace Landstalker;
using PickPoint = RoomProjection::PickPoint;

static void PostLayerBlockSelection(wxWindow* target, GLCanvas* canvas, int block_id) {
    if (!target) {
        return;
    }
    wxCommandEvent evt(EVT_GPU_LAYER_BLOCK_SELECT);
    evt.SetExtraLong(canvas->GetRoomNum());
    evt.SetInt(block_id);
    evt.SetClientData(canvas);
    wxPostEvent(target, evt);
}

void GLCanvas::ClearEditSelection() {
    m_background_has_selection = false;
    m_background_selected_x = 0;
    m_background_selected_y = 0;
    m_heightmap_selection_anchor_x = 0;
    m_heightmap_selection_anchor_y = 0;
    m_heightmap_selection_drag_anchor_x = 0;
    m_heightmap_selection_drag_anchor_y = 0;
    m_layer_selection_anchor_x = 0;
    m_layer_selection_anchor_y = 0;
    m_layer_selection_drag_anchor_x = 0;
    m_layer_selection_drag_anchor_y = 0;
    ResetLayerEditState();
    ResetHeightmapEditState();
    m_heightmap_selected_cells.clear();
    m_layer_selected_cells.clear();
    if (HasCapture()) {
        ReleaseMouse();
    }
    NotifyHeightmapTargetChanged();
}

void GLCanvas::BeginLayerSelectionDrag(int x, int y, bool add_to_selection, bool subtract_from_selection, bool parallelogram_selection) {
    m_layer_dragging_select = true;
    m_layer_selection_add = add_to_selection && !subtract_from_selection;
    m_layer_selection_subtract = subtract_from_selection;
    m_layer_selection_parallelogram = parallelogram_selection;
    m_layer_selection_drag_base = m_layer_selected_cells;
    m_layer_selection_drag_anchor_x = x;
    m_layer_selection_drag_anchor_y = y;

    if (!m_layer_selection_add && !m_layer_selection_subtract) {
        m_layer_selection_drag_base.clear();
    }

    if (!m_layer_selection_subtract) {
        m_layer_selection_anchor_x = x;
        m_layer_selection_anchor_y = y;
    }
    m_background_selected_x = x;
    m_background_selected_y = y;
    UpdateLayerSelectionDrag(x, y);
}

void GLCanvas::UpdateLayerSelectionDrag(int x, int y) {
    auto map = CurrentRoomMap();
    if (!map) {
        return;
    }

    const int width = map->GetWidth();
    const int height = map->GetHeight();
    if (width <= 0 || height <= 0) {
        return;
    }
    m_background_selected_x = std::clamp(x, 0, width - 1);
    m_background_selected_y = std::clamp(y, 0, height - 1);
    m_background_has_selection = true;

    m_layer_selected_cells = m_layer_selection_drag_base;
    auto apply_cell = [this, width, height](int cell_x, int cell_y) {
        if (cell_x < 0 || cell_y < 0 || cell_x >= width || cell_y >= height) {
            return;
        }
        if (m_layer_selection_subtract) {
            m_layer_selected_cells.erase({cell_x, cell_y});
        } else {
            m_layer_selected_cells.insert({cell_x, cell_y});
        }
    };

    if (m_layer_selection_parallelogram) {
        int anchor_u = m_layer_selection_drag_anchor_x - m_layer_selection_drag_anchor_y;
        int target_u = x - y;
        int min_u = std::min(anchor_u, target_u);
        int max_u = std::max(anchor_u, target_u);
        bool track_x_axis = target_u < anchor_u ||
            (target_u == anchor_u && x < m_layer_selection_drag_anchor_x);
        int anchor_axis = track_x_axis ? m_layer_selection_drag_anchor_x : m_layer_selection_drag_anchor_y;
        int target_axis = track_x_axis ? x : y;
        int min_axis = std::min(anchor_axis, target_axis);
        int max_axis = std::max(anchor_axis, target_axis);
        for (int cell_y = 0; cell_y < height; ++cell_y) {
            for (int cell_x = 0; cell_x < width; ++cell_x) {
                int u = cell_x - cell_y;
                int axis = track_x_axis ? cell_x : cell_y;
                if (u >= min_u && u <= max_u && axis >= min_axis && axis <= max_axis) {
                    apply_cell(cell_x, cell_y);
                }
            }
        }
    } else {
        int min_x = std::min(m_layer_selection_drag_anchor_x, x);
        int max_x = std::max(m_layer_selection_drag_anchor_x, x);
        int min_y = std::min(m_layer_selection_drag_anchor_y, y);
        int max_y = std::max(m_layer_selection_drag_anchor_y, y);
        for (int cell_y = std::max(min_y, 0); cell_y <= std::min(max_y, height - 1); ++cell_y) {
            for (int cell_x = std::max(min_x, 0); cell_x <= std::min(max_x, width - 1); ++cell_x) {
                apply_cell(cell_x, cell_y);
            }
        }
    }

    if (m_layer_selected_cells.empty()) {
        // Preserve the drag base so shrinking a subtraction restores cells.
        m_background_has_selection = false;
        return;
    }

    if (m_layer_selected_cells.find({m_layer_selection_anchor_x, m_layer_selection_anchor_y}) == m_layer_selected_cells.end()) {
        const auto& primary = *m_layer_selected_cells.begin();
        m_layer_selection_anchor_x = primary.first;
        m_layer_selection_anchor_y = primary.second;
    }
    m_background_selected_x = m_layer_selection_anchor_x;
    m_background_selected_y = m_layer_selection_anchor_y;
}

void GLCanvas::FinishLayerSelectionDrag() {
    m_layer_dragging_select = false;
    m_layer_selection_add = false;
    m_layer_selection_subtract = false;
    m_layer_selection_parallelogram = false;
    m_layer_selection_drag_base.clear();
    NotifyHeightmapTargetChanged();
    NotifyLayerBlockSelected();
}

bool GLCanvas::IsLayerCellSelected(int x, int y) const {
    return m_layer_selected_cells.find({x, y}) != m_layer_selected_cells.end();
}

void GLCanvas::BeginLayerSelectionMoveDrag(int x, int y) {
    auto map = CurrentRoomMap();
    if (!map || !IsLayerCellSelected(x, y)) {
        return;
    }

    m_layer_dragging_selection_move = true;
    m_layer_selection_move_anchor_x = x;
    m_layer_selection_move_anchor_y = y;
    m_layer_selection_move_delta_x = 0;
    m_layer_selection_move_delta_y = 0;
    m_layer_selection_move_values.clear();

    Tilemap3D::Layer layer = CurrentEditLayer();
    const int width = map->GetWidth();
    const int height = map->GetHeight();
    for (const auto& cell : m_layer_selected_cells) {
        int cell_x = cell.first;
        int cell_y = cell.second;
        if (cell_x < 0 || cell_y < 0 || cell_x >= width || cell_y >= height) {
            continue;
        }
        int block_index = cell_y * width + cell_x;
        if (block_index < 0 || block_index >= map->GetWidth() * map->GetHeight()) {
            continue;
        }
        m_layer_selection_move_values[cell] = map->GetBlock(static_cast<uint16_t>(block_index), layer).value;
    }
}

void GLCanvas::UpdateLayerSelectionMoveDrag(int x, int y) {
    auto map = CurrentRoomMap();
    if (!map || !m_layer_dragging_selection_move) {
        return;
    }

    int dx = x - m_layer_selection_move_anchor_x;
    int dy = y - m_layer_selection_move_anchor_y;
    int min_dx = 0;
    int max_dx = 0;
    int min_dy = 0;
    int max_dy = 0;
    bool first = true;
    const int width = map->GetWidth();
    const int height = map->GetHeight();
    for (const auto& cell : m_layer_selected_cells) {
        int cell_min_dx = -cell.first;
        int cell_max_dx = width - 1 - cell.first;
        int cell_min_dy = -cell.second;
        int cell_max_dy = height - 1 - cell.second;
        if (first) {
            min_dx = cell_min_dx;
            max_dx = cell_max_dx;
            min_dy = cell_min_dy;
            max_dy = cell_max_dy;
            first = false;
        } else {
            min_dx = std::max(min_dx, cell_min_dx);
            max_dx = std::min(max_dx, cell_max_dx);
            min_dy = std::max(min_dy, cell_min_dy);
            max_dy = std::min(max_dy, cell_max_dy);
        }
    }

    if (first || min_dx > max_dx || min_dy > max_dy) {
        CancelLayerGesture();
        return;
    }
    m_layer_selection_move_delta_x = std::clamp(dx, min_dx, max_dx);
    m_layer_selection_move_delta_y = std::clamp(dy, min_dy, max_dy);
}

void GLCanvas::CommitLayerSelectionMoveDrag() {
    auto map = CurrentRoomMap();
    if (!map || !m_layer_dragging_selection_move) {
        CancelLayerSelectionMoveDrag();
        return;
    }

    int dx = m_layer_selection_move_delta_x;
    int dy = m_layer_selection_move_delta_y;
    if (dx == 0 && dy == 0) {
        CancelLayerSelectionMoveDrag();
        return;
    }

    const int width = map->GetWidth();
    const int height = map->GetHeight();
    std::map<std::pair<int, int>, uint16_t> changes;
    std::set<std::pair<int, int>> moved_selection;
    for (const auto& source : m_layer_selection_move_values) {
        int x = source.first.first;
        int y = source.first.second;
        if (x < 0 || y < 0 || x >= width || y >= height ||
            x + dx < 0 || y + dy < 0 || x + dx >= width || y + dy >= height) {
            CancelLayerSelectionMoveDrag();
            return;
        }
        changes[source.first] = 0;
    }
    for (const auto& source : m_layer_selection_move_values) {
        auto dest = std::make_pair(source.first.first + dx, source.first.second + dy);
        changes[dest] = source.second;
        moved_selection.insert(dest);
    }
    for (const auto& [point, block] : changes) {
        WriteLayerBlock(*map, point.first, point.second, block);
    }
    CommitLayerDrawStroke();

    m_layer_selected_cells = std::move(moved_selection);
    m_layer_selection_anchor_x += dx;
    m_layer_selection_anchor_y += dy;
    m_background_selected_x = m_layer_selection_anchor_x;
    m_background_selected_y = m_layer_selection_anchor_y;
    m_background_has_selection = !m_layer_selected_cells.empty();
    m_layer_dragging_selection_move = false;
    m_layer_selection_move_values.clear();
    m_layer_selection_move_anchor_x = -1;
    m_layer_selection_move_anchor_y = -1;
    m_layer_selection_move_delta_x = 0;
    m_layer_selection_move_delta_y = 0;
    NotifyLayerBlockSelected();
}

void GLCanvas::CancelLayerSelectionMoveDrag() {
    m_layer_dragging_selection_move = false;
    m_layer_selection_move_anchor_x = -1;
    m_layer_selection_move_anchor_y = -1;
    m_layer_selection_move_delta_x = 0;
    m_layer_selection_move_delta_y = 0;
    m_layer_selection_move_values.clear();
}

std::pair<int, int> GLCanvas::SnapLayerLineEnd(int start_x, int start_y, int end_x, int end_y) const {
    int dx = end_x - start_x;
    int dy = end_y - start_y;
    if (dx == 0 && dy == 0) {
        return {end_x, end_y};
    }

    int k = static_cast<int>(std::round(static_cast<double>(dx + dy) * 0.5));

    std::array<std::pair<int, int>, 3> candidates{{
        {end_x, start_y},
        {start_x, end_y},
        {start_x + k, start_y + k}
    }};

    auto distance_sq = [end_x, end_y](const std::pair<int, int>& point) {
        int ddx = point.first - end_x;
        int ddy = point.second - end_y;
        return ddx * ddx + ddy * ddy;
    };
    return *std::min_element(candidates.begin(), candidates.end(), [&](const auto& a, const auto& b) {
        return distance_sq(a) < distance_sq(b);
    });
}

std::vector<std::pair<int, int>> GLCanvas::BuildLayerScreenLineCells(int start_x, int start_y, int end_x, int end_y) const {
    std::set<std::pair<int, int>> unique_cells;
    const int width = m_mapRenderer.GetRoomWidth();
    const int height = m_mapRenderer.GetRoomHeight();
    if (width <= 0 || height <= 0) {
        return {};
    }

    auto to_screen = [](int x, int y) {
        return PickPoint{
            32.0f * static_cast<float>(x - y),
            16.0f * static_cast<float>(x + y)
        };
    };
    auto add_screen_point = [&](float sx, float sy) {
        float map_x = ((sy / 16.0f) + (sx / 32.0f)) * 0.5f;
        float map_y = ((sy / 16.0f) - (sx / 32.0f)) * 0.5f;
        int cell_x = static_cast<int>(std::round(map_x));
        int cell_y = static_cast<int>(std::round(map_y));
        if (cell_x >= 0 && cell_y >= 0 && cell_x < width && cell_y < height) {
            unique_cells.insert({cell_x, cell_y});
        }
    };

    PickPoint start = to_screen(start_x, start_y);
    PickPoint end = to_screen(end_x, end_y);
    float dx = end.x - start.x;
    float dy = end.y - start.y;
    float distance = std::sqrt(dx * dx + dy * dy);
    int steps = std::max(1, static_cast<int>(std::ceil(distance / 8.0f)));
    for (int i = 0; i <= steps; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(steps);
        add_screen_point(start.x + dx * t, start.y + dy * t);
    }

    return {unique_cells.begin(), unique_cells.end()};
}

std::vector<std::pair<int, int>> GLCanvas::BuildLayerScreenCircleCells(
    int start_x,
    int start_y,
    int end_x,
    int end_y,
    bool filled) const {
    std::vector<std::pair<int, int>> cells;
    const int width = m_mapRenderer.GetRoomWidth();
    const int height = m_mapRenderer.GetRoomHeight();

    auto to_screen = [](int x, int y) {
        return PickPoint{
            32.0f * static_cast<float>(x - y),
            16.0f * static_cast<float>(x + y)
        };
    };

    PickPoint start = to_screen(start_x, start_y);
    PickPoint end = to_screen(end_x, end_y);
    float min_x = std::min(start.x, end.x);
    float max_x = std::max(start.x, end.x);
    float min_y = std::min(start.y, end.y);
    float max_y = std::max(start.y, end.y);
    float radius_x = std::max(16.0f, (max_x - min_x + 32.0f) * 0.5f);
    float radius_y = std::max(8.0f, (max_y - min_y + 16.0f) * 0.5f);
    float center_x = (min_x + max_x) * 0.5f;
    float center_y = (min_y + max_y) * 0.5f;

    auto inside = [&](int x, int y) {
        PickPoint point = to_screen(x, y);
        float dx = (point.x - center_x) / radius_x;
        float dy = (point.y - center_y) / radius_y;
        return dx * dx + dy * dy <= 1.0f;
    };

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (!inside(x, y)) {
                continue;
            }
            bool outline = !inside(x - 1, y) || !inside(x + 1, y) ||
                           !inside(x, y - 1) || !inside(x, y + 1);
            if (filled || outline) {
                cells.push_back({x, y});
            }
        }
    }

    return cells;
}

std::vector<std::pair<int, int>> GLCanvas::BuildLayerSkewRectCells(
    int start_x,
    int start_y,
    int end_x,
    int end_y,
    bool filled,
    bool lock_equal) const {
    std::vector<std::pair<int, int>> cells;
    const int width = m_mapRenderer.GetRoomWidth();
    const int height = m_mapRenderer.GetRoomHeight();
    int anchor_u = start_x - start_y;
    int target_u = end_x - end_y;
    bool track_x_axis = target_u < anchor_u || (target_u == anchor_u && end_x < start_x);
    int anchor_axis = track_x_axis ? start_x : start_y;
    int target_axis = track_x_axis ? end_x : end_y;

    if (lock_equal) {
        int du = target_u - anchor_u;
        int da = target_axis - anchor_axis;
        int size = std::max(std::abs(du), std::abs(da));
        int step_u = du < 0 ? -1 : 1;
        int step_axis = da < 0 ? -1 : 1;
        target_u = anchor_u + step_u * size;
        target_axis = anchor_axis + step_axis * size;
    }

    int min_u = std::min(anchor_u, target_u);
    int max_u = std::max(anchor_u, target_u);
    int min_axis = std::min(anchor_axis, target_axis);
    int max_axis = std::max(anchor_axis, target_axis);

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            int u = x - y;
            int axis = track_x_axis ? x : y;
            if (u < min_u || u > max_u || axis < min_axis || axis > max_axis) {
                continue;
            }
            if (filled || u == min_u || u == max_u || axis == min_axis || axis == max_axis) {
                cells.push_back({x, y});
            }
        }
    }

    return cells;
}

std::vector<std::pair<int, int>> GLCanvas::BuildLayerSkewCircleCells(
    int start_x,
    int start_y,
    int end_x,
    int end_y,
    bool filled,
    bool lock_equal) const {
    std::vector<std::pair<int, int>> cells;
    const int width = m_mapRenderer.GetRoomWidth();
    const int height = m_mapRenderer.GetRoomHeight();
    int anchor_u = start_x - start_y;
    int target_u = end_x - end_y;
    bool track_x_axis = target_u < anchor_u || (target_u == anchor_u && end_x < start_x);
    int anchor_axis = track_x_axis ? start_x : start_y;
    int target_axis = track_x_axis ? end_x : end_y;

    if (lock_equal) {
        int du = target_u - anchor_u;
        int da = target_axis - anchor_axis;
        int size = std::max(std::abs(du), std::abs(da));
        int step_u = du < 0 ? -1 : 1;
        int step_axis = da < 0 ? -1 : 1;
        target_u = anchor_u + step_u * size;
        target_axis = anchor_axis + step_axis * size;
    }

    int min_u = std::min(anchor_u, target_u);
    int max_u = std::max(anchor_u, target_u);
    int min_axis = std::min(anchor_axis, target_axis);
    int max_axis = std::max(anchor_axis, target_axis);
    float radius_u = std::max(0.5f, (static_cast<float>(max_u - min_u) + 1.0f) * 0.5f);
    float radius_axis = std::max(0.5f, (static_cast<float>(max_axis - min_axis) + 1.0f) * 0.5f);
    float center_u = (static_cast<float>(min_u) + static_cast<float>(max_u) + 1.0f) * 0.5f;
    float center_axis = (static_cast<float>(min_axis) + static_cast<float>(max_axis) + 1.0f) * 0.5f;

    auto inside = [&](int u, int axis) {
        float du = (static_cast<float>(u) + 0.5f - center_u) / radius_u;
        float da = (static_cast<float>(axis) + 0.5f - center_axis) / radius_axis;
        return du * du + da * da <= 1.0f;
    };

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            int u = x - y;
            int axis = track_x_axis ? x : y;
            if (!inside(u, axis)) {
                continue;
            }
            bool outline = !inside(u - 1, axis) || !inside(u + 1, axis) ||
                           !inside(u, axis - 1) || !inside(u, axis + 1);
            if (filled || outline) {
                cells.push_back({x, y});
            }
        }
    }

    return cells;
}

void GLCanvas::BeginLayerLineDrag(int x, int y, bool shift_down, bool alt_down) {
    m_layer_dragging_line = true;
    m_layer_line_start_x = x;
    m_layer_line_start_y = y;
    UpdateLayerLineDrag(x, y, shift_down, alt_down);
}

void GLCanvas::UpdateLayerLineDrag(int x, int y, bool shift_down, bool alt_down) {
    auto map = CurrentRoomMap();
    if (!map || !m_layer_dragging_line) {
        return;
    }

    // Captured drags can extend far outside the window. Bound temporary
    // shape storage even at minimum zoom.
    const int extent = 2 * std::max(map->GetWidth(), map->GetHeight());
    x = std::clamp(x, -extent, extent * 2);
    y = std::clamp(y, -extent, extent * 2);
    std::pair<int, int> end{x, y};
    if (m_drawing_tool == DrawingTool::Line) {
        end = shift_down ? end : SnapLayerLineEnd(m_layer_line_start_x, m_layer_line_start_y, x, y);
    } else if (shift_down && !alt_down) {
        int dx = x - m_layer_line_start_x;
        int dy = y - m_layer_line_start_y;
        int size = std::max(std::abs(dx), std::abs(dy));
        int step_x = dx < 0 ? -1 : 1;
        int step_y = dy < 0 ? -1 : 1;
        end = {
            m_layer_line_start_x + step_x * size,
            m_layer_line_start_y + step_y * size
        };
    }
    int end_x = end.first;
    int end_y = end.second;

    switch (m_drawing_tool) {
        case DrawingTool::FilledRect:
            m_layer_line_preview_cells = alt_down ?
                BuildLayerSkewRectCells(m_layer_line_start_x, m_layer_line_start_y, end_x, end_y, true, shift_down) :
                BuildHeightmapRectCells(m_layer_line_start_x, m_layer_line_start_y, end_x, end_y, true);
            break;
        case DrawingTool::OutlineRect:
            m_layer_line_preview_cells = alt_down ?
                BuildLayerSkewRectCells(m_layer_line_start_x, m_layer_line_start_y, end_x, end_y, false, shift_down) :
                BuildHeightmapRectCells(m_layer_line_start_x, m_layer_line_start_y, end_x, end_y, false);
            break;
        case DrawingTool::FilledCircle:
            m_layer_line_preview_cells = alt_down ?
                BuildLayerSkewCircleCells(m_layer_line_start_x, m_layer_line_start_y, end_x, end_y, true, shift_down) :
                BuildLayerScreenCircleCells(m_layer_line_start_x, m_layer_line_start_y, end_x, end_y, true);
            break;
        case DrawingTool::OutlineCircle:
            m_layer_line_preview_cells = alt_down ?
                BuildLayerSkewCircleCells(m_layer_line_start_x, m_layer_line_start_y, end_x, end_y, false, shift_down) :
                BuildLayerScreenCircleCells(m_layer_line_start_x, m_layer_line_start_y, end_x, end_y, false);
            break;
        default:
            m_layer_line_preview_cells = shift_down ?
                BuildLayerScreenLineCells(m_layer_line_start_x, m_layer_line_start_y, end_x, end_y) :
                BuildHeightmapLineCells(m_layer_line_start_x, m_layer_line_start_y, end_x, end_y);
            break;
    }
}

void GLCanvas::CommitLayerLineDrag() {
    if (!m_layer_dragging_line || !m_background_clipboard_valid) {
        CancelLayerLineDrag();
        return;
    }

    if (auto map = CurrentRoomMap()) {
        for (const auto& [x, y] : m_layer_line_preview_cells)
            WriteLayerBlock(*map, x, y, m_background_clipboard_block_id);
    }
    CancelLayerLineDrag();
    CommitLayerDrawStroke();
}

void GLCanvas::CancelLayerLineDrag() {
    m_layer_dragging_line = false;
    m_layer_line_preview_cells.clear();
    m_layer_line_start_x = -1;
    m_layer_line_start_y = -1;
    m_layer_draw_dirty = false;
}

void GLCanvas::BeginHeightmapSelectionDrag(int x, int y, bool add_to_selection, bool subtract_from_selection) {
    m_heightmap_dragging_select = true;
    m_heightmap_selection_add = add_to_selection && !subtract_from_selection;
    m_heightmap_selection_subtract = subtract_from_selection;
    m_heightmap_selection_drag_base = m_heightmap_selected_cells;
    m_heightmap_selection_drag_anchor_x = x;
    m_heightmap_selection_drag_anchor_y = y;

    if (!m_heightmap_selection_add && !m_heightmap_selection_subtract) {
        m_heightmap_selection_drag_base.clear();
    }

    if (!m_heightmap_selection_subtract) {
        m_heightmap_selection_anchor_x = x;
        m_heightmap_selection_anchor_y = y;
    }
    m_background_selected_x = x;
    m_background_selected_y = y;
    UpdateHeightmapSelectionDrag(x, y);
}

void GLCanvas::UpdateHeightmapSelectionDrag(int x, int y) {
    auto map = CurrentRoomMap();
    if (!map) {
        return;
    }

    const int width = map->GetHeightmapWidth();
    const int height = map->GetHeightmapHeight();
    if (width <= 0 || height <= 0) {
        return;
    }

    m_background_selected_x = std::clamp(x, 0, width - 1);
    m_background_selected_y = std::clamp(y, 0, height - 1);
    m_background_has_selection = true;

    int min_x = std::min(m_heightmap_selection_drag_anchor_x, x);
    int max_x = std::max(m_heightmap_selection_drag_anchor_x, x);
    int min_y = std::min(m_heightmap_selection_drag_anchor_y, y);
    int max_y = std::max(m_heightmap_selection_drag_anchor_y, y);

    m_heightmap_selected_cells = m_heightmap_selection_drag_base;
    for (int cell_y = std::max(min_y, 0); cell_y <= std::min(max_y, height - 1); ++cell_y) {
        for (int cell_x = std::max(min_x, 0); cell_x <= std::min(max_x, width - 1); ++cell_x) {
            if (m_heightmap_selection_subtract) {
                m_heightmap_selected_cells.erase({cell_x, cell_y});
            } else {
                m_heightmap_selected_cells.insert({cell_x, cell_y});
            }
        }
    }

    if (m_heightmap_selected_cells.empty()) {
        // Keep the drag base, so reducing a subtraction can restore cells.
        m_background_has_selection = false;
        return;
    }

    if (m_heightmap_selected_cells.find({m_heightmap_selection_anchor_x, m_heightmap_selection_anchor_y}) == m_heightmap_selected_cells.end()) {
        const auto& primary = *m_heightmap_selected_cells.begin();
        m_heightmap_selection_anchor_x = primary.first;
        m_heightmap_selection_anchor_y = primary.second;
    }
    if (!IsHeightmapCellSelected(m_background_selected_x, m_background_selected_y)) {
        m_background_selected_x = m_heightmap_selection_anchor_x;
        m_background_selected_y = m_heightmap_selection_anchor_y;
    }
}

void GLCanvas::FinishHeightmapSelectionDrag() {
    m_heightmap_dragging_select = false;
    m_heightmap_selection_add = false;
    m_heightmap_selection_subtract = false;
    m_heightmap_selection_drag_base.clear();
    NotifyHeightmapTargetChanged();
}

bool GLCanvas::IsHeightmapCellSelected(int x, int y) const {
    return m_heightmap_selected_cells.find({x, y}) != m_heightmap_selected_cells.end();
}

void GLCanvas::BeginHeightmapSelectionMoveDrag(int x, int y) {
    auto map = CurrentRoomMap();
    if (!map || !IsHeightmapCellSelected(x, y)) {
        return;
    }

    m_heightmap_dragging_selection_move = true;
    m_heightmap_selection_move_anchor_x = x;
    m_heightmap_selection_move_anchor_y = y;
    m_heightmap_selection_move_delta_x = 0;
    m_heightmap_selection_move_delta_y = 0;
    m_heightmap_selection_move_values.clear();

    for (const auto& cell : m_heightmap_selected_cells) {
        int cell_x = cell.first;
        int cell_y = cell.second;
        if (cell_x < 0 || cell_y < 0 || cell_x >= map->GetHeightmapWidth() || cell_y >= map->GetHeightmapHeight()) {
            continue;
        }
        m_heightmap_selection_move_values[cell] = map->GetHeightmapCell({cell_x, cell_y});
    }
}

void GLCanvas::UpdateHeightmapSelectionMoveDrag(int x, int y) {
    auto map = CurrentRoomMap();
    if (!map || !m_heightmap_dragging_selection_move) {
        return;
    }

    int dx = x - m_heightmap_selection_move_anchor_x;
    int dy = y - m_heightmap_selection_move_anchor_y;
    int min_dx = 0;
    int max_dx = 0;
    int min_dy = 0;
    int max_dy = 0;
    bool first = true;
    for (const auto& cell : m_heightmap_selected_cells) {
        int cell_x = cell.first;
        int cell_y = cell.second;
        int cell_min_dx = -cell_x;
        int cell_max_dx = map->GetHeightmapWidth() - 1 - cell_x;
        int cell_min_dy = -cell_y;
        int cell_max_dy = map->GetHeightmapHeight() - 1 - cell_y;
        if (first) {
            min_dx = cell_min_dx;
            max_dx = cell_max_dx;
            min_dy = cell_min_dy;
            max_dy = cell_max_dy;
            first = false;
        } else {
            min_dx = std::max(min_dx, cell_min_dx);
            max_dx = std::min(max_dx, cell_max_dx);
            min_dy = std::max(min_dy, cell_min_dy);
            max_dy = std::min(max_dy, cell_max_dy);
        }
    }

    if (first || min_dx > max_dx || min_dy > max_dy) {
        EndHeightmapGesture();
        return;
    }
    m_heightmap_selection_move_delta_x = std::clamp(dx, min_dx, max_dx);
    m_heightmap_selection_move_delta_y = std::clamp(dy, min_dy, max_dy);
}

void GLCanvas::CommitHeightmapSelectionMoveDrag() {
    auto map = CurrentRoomMap();
    if (!map || !m_heightmap_dragging_selection_move) {
        CancelHeightmapSelectionMoveDrag();
        return;
    }

    int dx = m_heightmap_selection_move_delta_x;
    int dy = m_heightmap_selection_move_delta_y;
    if (dx == 0 && dy == 0) {
        CancelHeightmapSelectionMoveDrag();
        return;
    }

    std::set<std::pair<int, int>> moved_selection;
    for (const auto& [source, value] : m_heightmap_selection_move_values) {
        const int x = source.first + dx;
        const int y = source.second + dy;
        if (x < 0 || y < 0 || x >= map->GetHeightmapWidth() || y >= map->GetHeightmapHeight()) {
            CancelHeightmapSelectionMoveDrag();
            return;
        }
        moved_selection.emplace(x, y);
    }
    for (const auto& [source, value] : m_heightmap_selection_move_values) {
        if (!moved_selection.count(source))
            WriteHeightmapCell(*map, source.first, source.second, kClearedHeightmapCell);
    }
    for (const auto& [source, value] : m_heightmap_selection_move_values)
        WriteHeightmapCell(*map, source.first + dx, source.second + dy, value);

    m_heightmap_selected_cells = std::move(moved_selection);
    if (!m_heightmap_selected_cells.empty()) {
        auto primary = m_heightmap_selected_cells.find({
            m_heightmap_selection_anchor_x + dx,
            m_heightmap_selection_anchor_y + dy
        });
        if (primary == m_heightmap_selected_cells.end()) {
            primary = m_heightmap_selected_cells.begin();
        }
        m_heightmap_selection_anchor_x = primary->first;
        m_heightmap_selection_anchor_y = primary->second;
        m_background_selected_x = primary->first;
        m_background_selected_y = primary->second;
        m_background_has_selection = true;
    }

    CancelHeightmapSelectionMoveDrag();
    CommitHeightmapDrawStroke();
}

void GLCanvas::CancelHeightmapSelectionMoveDrag() {
    m_heightmap_dragging_selection_move = false;
    m_heightmap_selection_move_anchor_x = -1;
    m_heightmap_selection_move_anchor_y = -1;
    m_heightmap_selection_move_delta_x = 0;
    m_heightmap_selection_move_delta_y = 0;
    m_heightmap_selection_move_values.clear();
}

bool GLCanvas::IsHeightmapBrushTool() const {
    return m_drawing_tool == DrawingTool::Draw ||
           m_drawing_tool == DrawingTool::FloodFill ||
           IsHeightmapShapeTool();
}

bool GLCanvas::IsHeightmapShapeTool() const {
    return m_drawing_tool == DrawingTool::Line ||
           m_drawing_tool == DrawingTool::FilledRect ||
           m_drawing_tool == DrawingTool::OutlineRect ||
           m_drawing_tool == DrawingTool::FilledCircle ||
           m_drawing_tool == DrawingTool::OutlineCircle;
}

bool GLCanvas::IsHeightmapPreviewTool() const {
    return IsHeightmapBrushTool() || m_drawing_tool == DrawingTool::Stamp;
}

std::pair<int, int> GLCanvas::SnapHeightmapLineEnd(int start_x, int start_y, int end_x, int end_y) const {
    int dx = end_x - start_x;
    int dy = end_y - start_y;
    int abs_dx = std::abs(dx);
    int abs_dy = std::abs(dy);

    if (abs_dx == 0 && abs_dy == 0) {
        return {end_x, end_y};
    }
    if (abs_dx * 2 < abs_dy) {
        return {start_x, end_y};
    }
    if (abs_dy * 2 < abs_dx) {
        return {end_x, start_y};
    }

    int distance = std::max(abs_dx, abs_dy);
    int snapped_x = start_x + (dx < 0 ? -distance : distance);
    int snapped_y = start_y + (dy < 0 ? -distance : distance);
    return {snapped_x, snapped_y};
}

std::vector<std::pair<int, int>> GLCanvas::BuildHeightmapLineCells(int start_x, int start_y, int end_x, int end_y) const {
    std::vector<std::pair<int, int>> cells;
    int dx = std::abs(end_x - start_x);
    int sx = start_x < end_x ? 1 : -1;
    int dy = -std::abs(end_y - start_y);
    int sy = start_y < end_y ? 1 : -1;
    int err = dx + dy;

    while (true) {
        cells.push_back({start_x, start_y});
        if (start_x == end_x && start_y == end_y) {
            break;
        }
        int twice_err = 2 * err;
        if (twice_err >= dy) {
            err += dy;
            start_x += sx;
        }
        if (twice_err <= dx) {
            err += dx;
            start_y += sy;
        }
    }

    return cells;
}

std::vector<std::pair<int, int>> GLCanvas::BuildHeightmapRectCells(int start_x, int start_y, int end_x, int end_y, bool filled) const {
    std::vector<std::pair<int, int>> cells;
    int min_x = std::min(start_x, end_x);
    int max_x = std::max(start_x, end_x);
    int min_y = std::min(start_y, end_y);
    int max_y = std::max(start_y, end_y);

    for (int y = min_y; y <= max_y; ++y) {
        for (int x = min_x; x <= max_x; ++x) {
            if (filled || x == min_x || x == max_x || y == min_y || y == max_y) {
                cells.push_back({x, y});
            }
        }
    }
    return cells;
}

std::vector<std::pair<int, int>> GLCanvas::BuildHeightmapCircleCells(int start_x, int start_y, int end_x, int end_y, bool filled) const {
    std::vector<std::pair<int, int>> cells;
    int min_x = std::min(start_x, end_x);
    int max_x = std::max(start_x, end_x);
    int min_y = std::min(start_y, end_y);
    int max_y = std::max(start_y, end_y);

    float radius_x = std::max(0.5f, (static_cast<float>(max_x - min_x) + 1.0f) * 0.5f);
    float radius_y = std::max(0.5f, (static_cast<float>(max_y - min_y) + 1.0f) * 0.5f);
    float center_x = (static_cast<float>(min_x) + static_cast<float>(max_x) + 1.0f) * 0.5f;
    float center_y = (static_cast<float>(min_y) + static_cast<float>(max_y) + 1.0f) * 0.5f;

    auto inside = [&](int x, int y) {
        float dx = (static_cast<float>(x) + 0.5f - center_x) / radius_x;
        float dy = (static_cast<float>(y) + 0.5f - center_y) / radius_y;
        return dx * dx + dy * dy <= 1.0f;
    };

    for (int y = min_y; y <= max_y; ++y) {
        for (int x = min_x; x <= max_x; ++x) {
            if (!inside(x, y)) {
                continue;
            }
            bool outline = !inside(x - 1, y) || !inside(x + 1, y) || !inside(x, y - 1) || !inside(x, y + 1);
            if (filled || outline) {
                cells.push_back({x, y});
            }
        }
    }
    return cells;
}

std::map<std::pair<int, int>, uint16_t> GLCanvas::BuildHeightmapStampCells(int x, int y) const {
    std::map<std::pair<int, int>, uint16_t> cells;
    auto map = CurrentRoomMap();
    int primary_x = PrimaryHeightmapCellX();
    int primary_y = PrimaryHeightmapCellY();
    if (!map || x < 0 || y < 0 || x >= map->GetHeightmapWidth() || y >= map->GetHeightmapHeight() ||
        primary_x < 0 || primary_y < 0) {
        return cells;
    }

    int dx = x - primary_x;
    int dy = y - primary_y;
    for (const auto& source : m_heightmap_selected_cells) {
        int source_x = source.first;
        int source_y = source.second;
        int target_x = source_x + dx;
        int target_y = source_y + dy;
        if (source_x < 0 || source_y < 0 ||
            source_x >= map->GetHeightmapWidth() || source_y >= map->GetHeightmapHeight() ||
            target_x < 0 || target_y < 0 ||
            target_x >= map->GetHeightmapWidth() || target_y >= map->GetHeightmapHeight()) {
            continue;
        }
        cells[{target_x, target_y}] = map->GetHeightmapCell({source_x, source_y});
    }

    return cells;
}

void GLCanvas::ApplyHeightmapStampAt(int x, int y) {
    auto map = CurrentRoomMap();
    if (!map) {
        return;
    }

    for (const auto& [source, value] : m_heightmap_stamp_source) {
        WriteHeightmapCell(*map, source.first + x - m_heightmap_selection_anchor_x,
                           source.second + y - m_heightmap_selection_anchor_y, value);
    }
}

void GLCanvas::ApplyHeightmapFloodFillAt(int x, int y) {
    auto map = CurrentRoomMap();
    if (!map || !m_heightmap_clipboard_valid) return;
    for (const auto& [cx, cy] : HeightmapEditing::FloodFillCells(*map, x, y, m_heightmap_clipboard_cell))
        WriteHeightmapCell(*map, cx, cy, m_heightmap_clipboard_cell);
    CommitHeightmapDrawStroke();
}

void GLCanvas::BeginHeightmapLineDrag(int x, int y, bool shift_down) {
    m_heightmap_dragging_line = true;
    m_heightmap_line_start_x = x;
    m_heightmap_line_start_y = y;
    UpdateHeightmapLineDrag(x, y, shift_down);
}

void GLCanvas::UpdateHeightmapLineDrag(int x, int y, bool shift_down) {
    auto map = CurrentRoomMap();
    if (!map || m_heightmap_line_start_x < 0 || m_heightmap_line_start_y < 0) {
        m_heightmap_line_preview_cells.clear();
        return;
    }

    // Captured mouse coordinates can be far outside the grid.
    const int extent = 2 * std::max(map->GetHeightmapWidth(), map->GetHeightmapHeight());
    x = std::clamp(x, -extent, extent * 2);
    y = std::clamp(y, -extent, extent * 2);
    std::pair<int, int> end{x, y};
    if (m_drawing_tool == DrawingTool::Line) {
        end = shift_down ? end : SnapHeightmapLineEnd(m_heightmap_line_start_x, m_heightmap_line_start_y, x, y);
    } else if (shift_down) {
        int dx = x - m_heightmap_line_start_x;
        int dy = y - m_heightmap_line_start_y;
        int size = std::max(std::abs(dx), std::abs(dy));
        int step_x = dx < 0 ? -1 : 1;
        int step_y = dy < 0 ? -1 : 1;
        end = {
            m_heightmap_line_start_x + step_x * size,
            m_heightmap_line_start_y + step_y * size
        };
    }
    auto [end_x, end_y] = end;

    switch (m_drawing_tool) {
        case DrawingTool::FilledRect:
            m_heightmap_line_preview_cells = BuildHeightmapRectCells(m_heightmap_line_start_x, m_heightmap_line_start_y, end_x, end_y, true);
            break;
        case DrawingTool::OutlineRect:
            m_heightmap_line_preview_cells = BuildHeightmapRectCells(m_heightmap_line_start_x, m_heightmap_line_start_y, end_x, end_y, false);
            break;
        case DrawingTool::FilledCircle:
            m_heightmap_line_preview_cells = BuildHeightmapCircleCells(m_heightmap_line_start_x, m_heightmap_line_start_y, end_x, end_y, true);
            break;
        case DrawingTool::OutlineCircle:
            m_heightmap_line_preview_cells = BuildHeightmapCircleCells(m_heightmap_line_start_x, m_heightmap_line_start_y, end_x, end_y, false);
            break;
        default:
            m_heightmap_line_preview_cells = BuildHeightmapLineCells(m_heightmap_line_start_x, m_heightmap_line_start_y, end_x, end_y);
            break;
    }
}

void GLCanvas::CommitHeightmapLineDrag() {
    if (!m_heightmap_dragging_line || !m_heightmap_clipboard_valid) {
        EndHeightmapGesture();
        return;
    }

    if (auto map = CurrentRoomMap()) {
        for (const auto& [x, y] : m_heightmap_line_preview_cells)
            WriteHeightmapCell(*map, x, y, m_heightmap_clipboard_cell);
    }
    m_heightmap_dragging_line = false;
    m_heightmap_line_preview_cells.clear();
    CommitHeightmapDrawStroke();
}

void GLCanvas::ClampBackgroundSelection() {
    auto map = CurrentRoomMap();
    // Take dimensions from the map data, not the renderer: the renderer's cached
    // size lags the data until ReloadCurrentRoomMapView, so clamping against it
    // right after a row/column edit would leave the selection out of bounds.
    int width = m_mapRenderer.GetRoomWidth();
    int height = m_mapRenderer.GetRoomHeight();
    if (map) {
        width = IsHeightmapEditMode() ? map->GetHeightmapWidth() : map->GetWidth();
        height = IsHeightmapEditMode() ? map->GetHeightmapHeight() : map->GetHeight();
    }
    if (width <= 0 || height <= 0) {
        m_background_has_selection = false;
        m_background_selected_x = 0;
        m_background_selected_y = 0;
        return;
    }
    m_background_selected_x = std::clamp(m_background_selected_x, 0, width - 1);
    m_background_selected_y = std::clamp(m_background_selected_y, 0, height - 1);
    m_heightmap_selection_anchor_x = std::clamp(m_heightmap_selection_anchor_x, 0, width - 1);
    m_heightmap_selection_anchor_y = std::clamp(m_heightmap_selection_anchor_y, 0, height - 1);
    if (IsLayerEditMode()) {
        for (auto it = m_layer_selected_cells.begin(); it != m_layer_selected_cells.end();) {
            if (it->first < 0 || it->second < 0 || it->first >= width || it->second >= height)
                it = m_layer_selected_cells.erase(it);
            else ++it;
        }
        m_background_has_selection = !m_layer_selected_cells.empty();
        if (!m_background_has_selection) return;
        if (!IsLayerCellSelected(m_background_selected_x, m_background_selected_y)) {
            m_background_selected_x = m_layer_selected_cells.begin()->first;
            m_background_selected_y = m_layer_selected_cells.begin()->second;
        }
        m_layer_selection_anchor_x = m_background_selected_x;
        m_layer_selection_anchor_y = m_background_selected_y;
        return;
    }
    if (IsHeightmapEditMode() && map) {
        for (auto it = m_heightmap_selected_cells.begin(); it != m_heightmap_selected_cells.end(); ) {
            if (it->first < 0 || it->second < 0 || it->first >= width || it->second >= height) {
                it = m_heightmap_selected_cells.erase(it);
            } else {
                ++it;
            }
        }
        if (m_heightmap_selected_cells.empty()) {
            m_background_has_selection = false;
            return;
        }
        if (!IsHeightmapCellSelected(m_heightmap_selection_anchor_x, m_heightmap_selection_anchor_y)) {
            m_heightmap_selection_anchor_x = m_heightmap_selected_cells.begin()->first;
            m_heightmap_selection_anchor_y = m_heightmap_selected_cells.begin()->second;
        }
        if (!IsHeightmapCellSelected(m_background_selected_x, m_background_selected_y)) {
            m_background_selected_x = m_heightmap_selection_anchor_x;
            m_background_selected_y = m_heightmap_selection_anchor_y;
        }
    }
    m_background_has_selection = true;
}

void GLCanvas::SetSelectedCell(int x, int y) {
    auto map = CurrentRoomMap();
    const bool heightmap = IsHeightmapEditMode();
    int width = 0;
    int height = 0;
    if (map) {
        width = heightmap ? map->GetHeightmapWidth() : map->GetWidth();
        height = heightmap ? map->GetHeightmapHeight() : map->GetHeight();
    }
    if (width <= 0 || height <= 0) {
        m_background_has_selection = false;
        m_background_selected_x = 0;
        m_background_selected_y = 0;
        return;
    }
    x = std::clamp(x, 0, width - 1);
    y = std::clamp(y, 0, height - 1);
    m_background_selected_x = x;
    m_background_selected_y = y;
    m_heightmap_selection_anchor_x = x;
    m_heightmap_selection_anchor_y = y;
    m_layer_selection_anchor_x = x;
    m_layer_selection_anchor_y = y;
    if (heightmap) {
        m_heightmap_selected_cells.clear();
        m_heightmap_selected_cells.insert({x, y});
    } else {
        m_layer_selected_cells.clear();
        m_layer_selected_cells.insert({x, y});
    }
    m_background_has_selection = true;
}

void GLCanvas::MoveBackgroundSelection(int dx, int dy) {
    int base_x = m_background_has_selection ? m_background_selected_x : 0;
    int base_y = m_background_has_selection ? m_background_selected_y : 0;
    // Route through SetSelectedCell so the highlighted cell set follows the move
    // in both layer and heightmap modes, not just the primary index.
    SetSelectedCell(base_x + dx, base_y + dy);
    NotifyHeightmapTargetChanged();
    NotifyLayerBlockSelected();
}

std::shared_ptr<Tilemap3D> GLCanvas::CurrentRoomMap() const {
    auto rd = m_gd ? m_gd->GetRoomData() : nullptr;
    if (!rd || m_current_room >= rd->GetRoomCount() || !rd->GetRoom(m_current_room)) {
        return nullptr;
    }
    auto map_entry = rd->GetMapForRoom(m_current_room);
    return map_entry ? map_entry->GetData() : nullptr;
}

int GLCanvas::SelectedBackgroundBlockIndex() const {
    if (!m_background_has_selection || m_background_selected_x < 0 || m_background_selected_y < 0) {
        return -1;
    }
    auto map = CurrentRoomMap();
    if (!map || m_background_selected_x >= map->GetWidth() || m_background_selected_y >= map->GetHeight()) {
        return -1;
    }
    return m_background_selected_y * map->GetWidth() + m_background_selected_x;
}

int GLCanvas::SelectedHeightmapCellX() const {
    auto map = CurrentRoomMap();
    if (!map || !m_background_has_selection) {
        return -1;
    }
    if (m_background_selected_x < 0 || m_background_selected_x >= map->GetHeightmapWidth()) {
        return -1;
    }
    return m_background_selected_x;
}

int GLCanvas::SelectedHeightmapCellY() const {
    auto map = CurrentRoomMap();
    if (!map || !m_background_has_selection) {
        return -1;
    }
    if (m_background_selected_y < 0 || m_background_selected_y >= map->GetHeightmapHeight()) {
        return -1;
    }
    return m_background_selected_y;
}

int GLCanvas::PrimaryHeightmapCellX() const {
    auto map = CurrentRoomMap();
    if (!map || !m_background_has_selection) {
        return -1;
    }
    if (m_heightmap_selection_anchor_x < 0 || m_heightmap_selection_anchor_x >= map->GetHeightmapWidth()) {
        return -1;
    }
    return m_heightmap_selection_anchor_x;
}

int GLCanvas::PrimaryHeightmapCellY() const {
    auto map = CurrentRoomMap();
    if (!map || !m_background_has_selection) {
        return -1;
    }
    if (m_heightmap_selection_anchor_y < 0 || m_heightmap_selection_anchor_y >= map->GetHeightmapHeight()) {
        return -1;
    }
    return m_heightmap_selection_anchor_y;
}

namespace {
uint8_t HeightmapCellType(uint16_t value) {
    return static_cast<uint8_t>(value & 0x00FF);
}

uint8_t HeightmapCellHeight(uint16_t value) {
    return static_cast<uint8_t>((value >> 8) & 0x0F);
}

uint8_t HeightmapCellProps(uint16_t value) {
    return static_cast<uint8_t>((value >> 12) & 0x0F);
}


}

uint16_t GLCanvas::SelectedHeightmapCellValue() const {
    if (IsHeightmapBrushTool() && m_heightmap_clipboard_valid) {
        return m_heightmap_clipboard_cell;
    }
    auto map = CurrentRoomMap();
    int x = PrimaryHeightmapCellX();
    int y = PrimaryHeightmapCellY();
    if (map && x >= 0 && y >= 0) {
        return map->GetHeightmapCell({x, y});
    }
    return 0;
}

bool GLCanvas::HasSelectedLayerCell() const {
    return IsLayerEditMode() && IsLayerCellSelected(m_background_selected_x, m_background_selected_y) && SelectedBackgroundBlockIndex() >= 0;
}

bool GLCanvas::HasSelectedHeightmapCell() const {
    return IsHeightmapEditMode() && IsHeightmapCellSelected(PrimaryHeightmapCellX(), PrimaryHeightmapCellY());
}

bool GLCanvas::HasHeightmapEditTarget() const {
    return HasSelectedHeightmapCell() || (IsHeightmapBrushTool() && m_heightmap_clipboard_valid);
}

bool GLCanvas::CanInsertSelectedHeightmapRow() const {
    auto map = CurrentRoomMap();
    return HasSelectedHeightmapCell() && map && map->GetHeightmapWidth() < 64;
}

bool GLCanvas::CanInsertSelectedHeightmapColumn() const {
    auto map = CurrentRoomMap();
    return HasSelectedHeightmapCell() && map && map->GetHeightmapHeight() < 64;
}

bool GLCanvas::CanDeleteSelectedHeightmapRow() const {
    auto map = CurrentRoomMap();
    return HasSelectedHeightmapCell() && map && map->GetHeightmapWidth() > 1;
}

bool GLCanvas::CanDeleteSelectedHeightmapColumn() const {
    auto map = CurrentRoomMap();
    return HasSelectedHeightmapCell() && map && map->GetHeightmapHeight() > 1;
}

bool GLCanvas::CanIncreaseSelectedHeightmapHeight() const {
    if (IsHeightmapBrushTool()) {
        return m_heightmap_clipboard_valid && HeightmapCellHeight(m_heightmap_clipboard_cell) < 15;
    }
    auto map = CurrentRoomMap();
    int x = PrimaryHeightmapCellX();
    int y = PrimaryHeightmapCellY();
    if (map && x >= 0 && y >= 0) {
        return map->GetHeight({x, y}) < 15;
    }
    return false;
}

bool GLCanvas::CanDecreaseSelectedHeightmapHeight() const {
    if (IsHeightmapBrushTool()) {
        return m_heightmap_clipboard_valid && HeightmapCellHeight(m_heightmap_clipboard_cell) > 0;
    }
    auto map = CurrentRoomMap();
    int x = PrimaryHeightmapCellX();
    int y = PrimaryHeightmapCellY();
    if (map && x >= 0 && y >= 0) {
        return map->GetHeight({x, y}) > 0;
    }
    return false;
}

bool GLCanvas::CanInsertSelectedTilemapRow() const {
    auto map = CurrentRoomMap();
    return HasSelectedLayerCell() && map && map->GetWidth() < 64;
}

bool GLCanvas::CanInsertSelectedTilemapColumn() const {
    auto map = CurrentRoomMap();
    return HasSelectedLayerCell() && map && map->GetHeight() < 64;
}

bool GLCanvas::CanDeleteSelectedTilemapRow() const {
    auto map = CurrentRoomMap();
    return HasSelectedLayerCell() && map && map->GetWidth() > 1;
}

bool GLCanvas::CanDeleteSelectedTilemapColumn() const {
    auto map = CurrentRoomMap();
    return HasSelectedLayerCell() && map && map->GetHeight() > 1;
}

uint8_t GLCanvas::GetSelectedHeightmapType() const {
    return HeightmapCellType(SelectedHeightmapCellValue());
}

bool GLCanvas::IsSelectedHeightmapPlayerPassable() const {
    return (HeightmapCellProps(SelectedHeightmapCellValue()) & 0x04) == 0;
}

bool GLCanvas::IsSelectedHeightmapNpcPassable() const {
    return (HeightmapCellProps(SelectedHeightmapCellValue()) & 0x02) == 0;
}

bool GLCanvas::IsSelectedHeightmapRaftTrack() const {
    return (HeightmapCellProps(SelectedHeightmapCellValue()) & 0x01) == 0;
}

void GLCanvas::SetSelectedHeightmapType(uint8_t type) {
    EditHeightmapFields(type, 0x00ff);
}

void GLCanvas::ToggleSelectedHeightmapPlayerPassable() {
    EditHeightmapFields(SelectedHeightmapCellValue() ^ 0x4000, 0x4000);
}

void GLCanvas::ToggleSelectedHeightmapNpcPassable() {
    EditHeightmapFields(SelectedHeightmapCellValue() ^ 0x2000, 0x2000);
}

void GLCanvas::ToggleSelectedHeightmapRaftTrack() {
    EditHeightmapFields(SelectedHeightmapCellValue() ^ 0x1000, 0x1000);
}

void GLCanvas::AdjustSelectedHeightmapHeight(int delta) {
    const int height = HeightmapCellHeight(SelectedHeightmapCellValue());
    EditHeightmapFields(static_cast<uint16_t>(std::clamp(height + delta, 0, 15) << 8), 0x0f00);
}

void GLCanvas::ClearSelectedHeightmapCells() {
    if (!HasSelectedHeightmapCell()) return;
    auto map = CurrentRoomMap();
    if (!map) return;
    for (const auto& [x, y] : m_heightmap_selected_cells)
        WriteHeightmapCell(*map, x, y, kClearedHeightmapCell);
    CommitHeightmapDrawStroke();
    Refresh(false);
}

void GLCanvas::ClearSelectedLayerCells() {
    auto map = CurrentRoomMap();
    if (!map || !HasSelectedLayerCell()) {
        return;
    }

    for (const auto& [x, y] : m_layer_selected_cells) WriteLayerBlock(*map, x, y, 0);
    if (m_layer_draw_dirty) {
        CommitLayerDrawStroke();
        NotifyLayerBlockSelected();
        Refresh(false);
    }
}

bool GLCanvas::CanNudgeHeightmap(int left_delta, int top_delta) const {
    auto map = CurrentRoomMap();
    if (!map) {
        return false;
    }
    int new_left = static_cast<int>(map->GetLeft()) + left_delta;
    int new_top = static_cast<int>(map->GetTop()) + top_delta;
    if (new_left < 0 || new_left > 63 || new_top < 0 || new_top > 63) {
        return false;
    }
    // The offset positions the heightmap within the tilemap, so it also has to leave the
    // two overlapping. Without this the heightmap can be nudged clear of a small map -
    // one created from scratch is only 16x16 - taking the room's entities and warps with
    // it to somewhere they cannot be seen or reached.
    return new_left < static_cast<int>(map->GetWidth()) &&
           new_top < static_cast<int>(map->GetHeight());
}

void GLCanvas::NudgeHeightmap(int left_delta, int top_delta) {
    if (!IsHeightmapEditMode() || (!left_delta && !top_delta)) return;
    EndHeightmapGesture();
    auto map = CurrentRoomMap();
    if (!map || !CanNudgeHeightmap(left_delta, top_delta)) {
        return;
    }
    CaptureUndoState();
    map->SetLeft(static_cast<uint8_t>(static_cast<int>(map->GetLeft()) + left_delta));
    map->SetTop(static_cast<uint8_t>(static_cast<int>(map->GetTop()) + top_delta));
    m_mapRenderer.SetRoomOrigin(map->GetLeft(), map->GetTop());
    m_heightmapRenderer.LoadRoom(m_current_room);
    RefreshObjectPlacementsFromHeightmap();
    NotifyHeightmapChanged(true);
    NotifyHeightmapTargetChanged();
    Refresh(false);
}

void GLCanvas::InsertSelectedHeightmapRowBefore() {
    EndHeightmapGesture();
    if (!HasSelectedHeightmapCell()) return;
    auto map = CurrentRoomMap();
    int x = SelectedHeightmapCellX();
    if (!map || x < 0 || map->GetHeightmapWidth() >= 64) {
        return;
    }
    CaptureUndoState();
    // Insert a blank row before the selection; the new row takes its place, so
    // the selection stays on the same index.
    map->InsertHeightmapRowAt(static_cast<uint8_t>(x));
    SetSelectedCell(x, m_background_selected_y);
    m_heightmapRenderer.ClearHover();
    RefreshObjectPlacementsFromHeightmap();
    NotifyHeightmapChanged(false);
    NotifyHeightmapTargetChanged();
    Refresh();
}

void GLCanvas::InsertSelectedHeightmapRowAfter() {
    EndHeightmapGesture();
    if (!HasSelectedHeightmapCell()) return;
    auto map = CurrentRoomMap();
    int x = SelectedHeightmapCellX();
    if (!map || x < 0 || map->GetHeightmapWidth() >= 64) {
        return;
    }
    CaptureUndoState();
    // Insert a blank row after the selection and move onto the new row.
    map->InsertHeightmapRowAt(static_cast<uint8_t>(x + 1));
    SetSelectedCell(x + 1, m_background_selected_y);
    m_heightmapRenderer.ClearHover();
    RefreshObjectPlacementsFromHeightmap();
    NotifyHeightmapChanged(false);
    NotifyHeightmapTargetChanged();
    Refresh();
}

void GLCanvas::DeleteSelectedHeightmapRow() {
    EndHeightmapGesture();
    if (!HasSelectedHeightmapCell()) return;
    auto map = CurrentRoomMap();
    int x = SelectedHeightmapCellX();
    if (!map || x < 0 || map->GetHeightmapWidth() <= 1) {
        return;
    }
    CaptureUndoState();
    map->DeleteHeightmapRow(static_cast<uint8_t>(x));
    // Keep the selection on the same index; SetSelectedCell clamps it into the
    // shrunk heightmap so a repeated delete targets a valid, highlighted cell.
    SetSelectedCell(x, m_background_selected_y);
    m_heightmapRenderer.ClearHover();
    RefreshObjectPlacementsFromHeightmap();
    NotifyHeightmapChanged(false);
    NotifyHeightmapTargetChanged();
    Refresh();
}

void GLCanvas::InsertSelectedHeightmapColumnBefore() {
    EndHeightmapGesture();
    if (!HasSelectedHeightmapCell()) return;
    auto map = CurrentRoomMap();
    int y = SelectedHeightmapCellY();
    if (!map || y < 0 || map->GetHeightmapHeight() >= 64) {
        return;
    }
    CaptureUndoState();
    // Insert a blank column before the selection; the new column takes its
    // place, so the selection stays on the same index.
    map->InsertHeightmapColumnAt(static_cast<uint8_t>(y));
    SetSelectedCell(m_background_selected_x, y);
    m_heightmapRenderer.ClearHover();
    RefreshObjectPlacementsFromHeightmap();
    NotifyHeightmapChanged(false);
    NotifyHeightmapTargetChanged();
    Refresh();
}

void GLCanvas::InsertSelectedHeightmapColumnAfter() {
    EndHeightmapGesture();
    if (!HasSelectedHeightmapCell()) return;
    auto map = CurrentRoomMap();
    int y = SelectedHeightmapCellY();
    if (!map || y < 0 || map->GetHeightmapHeight() >= 64) {
        return;
    }
    CaptureUndoState();
    // Insert a blank column after the selection and move onto the new column.
    map->InsertHeightmapColumnAt(static_cast<uint8_t>(y + 1));
    SetSelectedCell(m_background_selected_x, y + 1);
    m_heightmapRenderer.ClearHover();
    RefreshObjectPlacementsFromHeightmap();
    NotifyHeightmapChanged(false);
    NotifyHeightmapTargetChanged();
    Refresh();
}

void GLCanvas::DeleteSelectedHeightmapColumn() {
    EndHeightmapGesture();
    if (!HasSelectedHeightmapCell()) return;
    auto map = CurrentRoomMap();
    int y = SelectedHeightmapCellY();
    if (!map || y < 0 || map->GetHeightmapHeight() <= 1) {
        return;
    }
    CaptureUndoState();
    map->DeleteHeightmapColumn(static_cast<uint8_t>(y));
    // Keep the selection on the same index; SetSelectedCell clamps it into the
    // shrunk heightmap so a repeated delete targets a valid, highlighted cell.
    SetSelectedCell(m_background_selected_x, y);
    m_heightmapRenderer.ClearHover();
    RefreshObjectPlacementsFromHeightmap();
    NotifyHeightmapChanged(false);
    NotifyHeightmapTargetChanged();
    Refresh();
}

uint16_t GLCanvas::SelectedBackgroundBlockId() const {
    auto map = CurrentRoomMap();
    int block_index = SelectedBackgroundBlockIndex();
    if (!map || block_index < 0) {
        return 0;
    }
    if (block_index >= map->GetWidth() * map->GetHeight()) {
        return 0;
    }
    return static_cast<uint16_t>(map->GetBlock(static_cast<uint16_t>(block_index), CurrentEditLayer()).value & 0x03FF);
}

void GLCanvas::CopySelectedBackgroundBlock() {
    int block_index = SelectedBackgroundBlockIndex();
    auto map = CurrentRoomMap();
    if (!map || block_index < 0) {
        return;
    }
    if (block_index >= map->GetWidth() * map->GetHeight()) {
        return;
    }
    m_background_clipboard_block_id = static_cast<uint16_t>(map->GetBlock(static_cast<uint16_t>(block_index), CurrentEditLayer()).value & 0x03FF);
    m_background_clipboard_valid = true;
    NotifyLayerBlockSelected();
}

void GLCanvas::CopyBackgroundBlockAt(int x, int y) {
    auto map = CurrentRoomMap();
    if (!map || x < 0 || y < 0 || x >= map->GetWidth() || y >= map->GetHeight()) {
        return;
    }
    int block_index = y * map->GetWidth() + x;
    if (block_index < 0 || block_index >= map->GetWidth() * map->GetHeight()) {
        return;
    }
    m_background_clipboard_block_id = static_cast<uint16_t>(map->GetBlock(static_cast<uint16_t>(block_index), CurrentEditLayer()).value & 0x03FF);
    m_background_clipboard_valid = true;
    PostLayerBlockSelection(EventTarget(), this, static_cast<int>(m_background_clipboard_block_id));
}

void GLCanvas::SetSelectedBlockId(int block) {
    if (block < 0) {
        m_background_clipboard_valid = false;
        m_background_clipboard_block_id = 0;
        Refresh();
        return;
    }
    m_background_clipboard_block_id = static_cast<uint16_t>(block & 0x03FF);
    m_background_clipboard_valid = true;
    if (IsLayerEditMode()) {
        PostLayerBlockSelection(EventTarget(), this, static_cast<int>(m_background_clipboard_block_id));
    }
    Refresh();
}

void GLCanvas::AdjustSelectedBlockId(int delta) {
    int block = m_background_clipboard_valid ? static_cast<int>(m_background_clipboard_block_id) : static_cast<int>(SelectedBackgroundBlockId());
    SetSelectedBlockId((block + delta) & 0x03FF);
}

void GLCanvas::CopySelectedHeightmapCell() {
    if (HasSelectedHeightmapCell()) CopyHeightmapCellAt(PrimaryHeightmapCellX(), PrimaryHeightmapCellY());
}

void GLCanvas::EditHeightmapFields(uint16_t value, uint16_t mask) {
    if (!IsHeightmapEditMode() || !HasHeightmapEditTarget() || HeightmapDragActive()) return;
    auto merge = [=](uint16_t old) {
        return HeightmapEditing::ReplaceFields(old, value, mask);
    };
    if (IsHeightmapBrushTool()) {
        const auto next = merge(m_heightmap_clipboard_cell);
        if (next == m_heightmap_clipboard_cell) return;
        m_heightmap_clipboard_cell = next;
        NotifyHeightmapTargetChanged();
    } else {
        auto map = CurrentRoomMap();
        if (!map) return;
        for (const auto& [x, y] : m_heightmap_selected_cells) {
            if (x < 0 || y < 0 || x >= map->GetHeightmapWidth() || y >= map->GetHeightmapHeight()) continue;
            WriteHeightmapCell(*map, x, y, merge(map->GetHeightmapCell({x, y})));
        }
        if (!m_heightmap_draw_dirty) return;
        UpdateHeightmapClipboardFromSelectedCell();
        CommitHeightmapDrawStroke();
    }
    Refresh(false);
}

void GLCanvas::CopyHeightmapCellAt(int x, int y) {
    auto map = CurrentRoomMap();
    if (!map || x < 0 || y < 0 || x >= map->GetHeightmapWidth() || y >= map->GetHeightmapHeight()) {
        return;
    }
    m_heightmap_clipboard_cell = map->GetHeightmapCell({x, y});
    m_heightmap_clipboard_valid = true;
    NotifyHeightmapTargetChanged();
}

void GLCanvas::UpdateHeightmapClipboardFromSelectedCell() {
    if (!HasSelectedHeightmapCell()) {
        return;
    }
    if (!IsHeightmapBrushTool()) {
        m_heightmap_clipboard_cell = SelectedHeightmapCellValue();
        m_heightmap_clipboard_valid = true;
    }
}

void GLCanvas::ReloadCurrentRoomMapView() {
    if (m_tileswap_preview_map) {
        m_mapRenderer.LoadPreviewRoom(m_current_room, m_tileswap_preview_map);
    } else {
        m_mapRenderer.LoadRoom(m_current_room);
    }
}

void GLCanvas::PasteSelectedBackgroundBlock() {
    if (!HasSelectedLayerCell()) return;
    PasteBackgroundBlockAt(m_background_selected_x, m_background_selected_y);
    CommitLayerDrawStroke();
}

std::vector<std::pair<int, int>> GLCanvas::BuildLayerFloodFillCells(int x, int y) const {
    std::vector<std::pair<int, int>> cells;
    auto map = CurrentRoomMap();
    const int width = map ? map->GetWidth() : 0;
    const int height = map ? map->GetHeight() : 0;
    if (!map || x < 0 || y < 0 || x >= width || y >= height) {
        return cells;
    }

    int start_index = y * width + x;
    if (start_index < 0 || start_index >= map->GetWidth() * map->GetHeight()) {
        return cells;
    }

    Tilemap3D::Layer layer = CurrentEditLayer();
    uint16_t target = map->GetBlock(static_cast<uint16_t>(start_index), layer).value;
    if (m_background_clipboard_valid && target == m_background_clipboard_block_id) return cells;
    std::vector<bool> visited(width * height);
    cells.emplace_back(x, y);
    visited[start_index] = true;
    for (size_t i = 0; i < cells.size(); ++i) {
        const auto cell = cells[i];
        static constexpr std::array<std::pair<int, int>, 6> neighbors = {{
            {1, 0}, {0, 1}, {-1, 0}, {0, -1}, {1, 1}, {-1, -1}
        }};
        for (const auto& [dx, dy] : neighbors) {
            const int nx = cell.first + dx, ny = cell.second + dy;
            if (nx < 0 || ny < 0 || nx >= width || ny >= height) continue;
            const int index = ny * width + nx;
            if (visited[index]) continue;
            visited[index] = true;
            if (map->GetBlock(static_cast<uint16_t>(index), layer).value == target)
                cells.emplace_back(nx, ny);
        }
    }
    return cells;
}

void GLCanvas::ApplyLayerFloodFillAt(int x, int y) {
    if (!m_background_clipboard_valid) {
        return;
    }

    if (auto map = CurrentRoomMap()) {
        for (const auto& [cx, cy] : BuildLayerFloodFillCells(x, y))
            WriteLayerBlock(*map, cx, cy, m_background_clipboard_block_id);
    }
    CommitLayerDrawStroke();
}

std::map<std::pair<int, int>, uint16_t> GLCanvas::BuildLayerStampCells(int x, int y) const {
    std::map<std::pair<int, int>, uint16_t> cells;
    auto map = CurrentRoomMap();
    if (!map || m_layer_selected_cells.empty() || m_layer_selection_anchor_x < 0 || m_layer_selection_anchor_y < 0) {
        return cells;
    }

    const int width = map ? map->GetWidth() : 0;
    const int height = map ? map->GetHeight() : 0;
    const int dx = x - m_layer_selection_anchor_x;
    const int dy = y - m_layer_selection_anchor_y;
    Tilemap3D::Layer layer = CurrentEditLayer();
    for (const auto& source : m_layer_selected_cells) {
        int source_x = source.first;
        int source_y = source.second;
        int target_x = source_x + dx;
        int target_y = source_y + dy;
        if (source_x < 0 || source_y < 0 || source_x >= width || source_y >= height ||
            target_x < 0 || target_y < 0 || target_x >= width || target_y >= height) {
            continue;
        }

        int source_index = source_y * width + source_x;
        if (source_index < 0 || source_index >= map->GetWidth() * map->GetHeight()) {
            continue;
        }
        cells[{target_x, target_y}] = map->GetBlock(static_cast<uint16_t>(source_index), layer).value;
    }

    return cells;
}

void GLCanvas::ApplyLayerStampAt(int x, int y) {
    auto map = CurrentRoomMap();
    if (!map) {
        return;
    }

    for (const auto& [source, block] : m_layer_stamp_source) {
        WriteLayerBlock(*map, source.first + x - m_layer_selection_anchor_x,
                        source.second + y - m_layer_selection_anchor_y, block);
    }
}

void GLCanvas::WriteLayerBlock(Tilemap3D& map, int x, int y, uint16_t block) {
    if (!IsLayerEditMode() || x < 0 || y < 0 || x >= map.GetWidth() || y >= map.GetHeight()) return;
    const auto index = static_cast<uint16_t>(y * map.GetWidth() + x);
    const auto layer = CurrentEditLayer();
    if (map.GetBlock(index, layer).value == block) return;
    if (!m_layer_draw_dirty) CaptureUndoState();
    map.SetBlock(block, index, layer);
    m_mapRenderer.InvalidateBlock(x, y, layer);
    m_layer_draw_dirty = true;
}

void GLCanvas::PasteBackgroundBlockAt(int x, int y) {
    auto map = CurrentRoomMap();
    if (map && m_background_clipboard_valid) WriteLayerBlock(*map, x, y, m_background_clipboard_block_id);
}

void GLCanvas::CommitLayerDrawStroke() {
    m_layer_draw_dirty = false;
    m_layer_stamp_source.clear();
}

void GLCanvas::PasteSelectedHeightmapCell() {
    if (!HasSelectedHeightmapCell() || !m_heightmap_clipboard_valid) return;
    auto map = CurrentRoomMap();
    if (!map) return;
    WriteHeightmapCell(*map, SelectedHeightmapCellX(), SelectedHeightmapCellY(), m_heightmap_clipboard_cell);
    CommitHeightmapDrawStroke();
}

void GLCanvas::WriteHeightmapCell(Tilemap3D& map, int x, int y, uint16_t value) {
    if (!IsHeightmapEditMode() || x < 0 || y < 0 ||
        x >= map.GetHeightmapWidth() || y >= map.GetHeightmapHeight()) return;
    const auto old = map.GetHeightmapCell({x, y});
    if (old == value) return;
    if (!m_heightmap_draw_dirty) CaptureUndoState();
    map.SetHeightmapCell({x, y}, value);
    m_heightmap_draw_dirty = true;
    if ((old ^ value) & 0xff00) m_heightmap_placement_dirty = true;
}

void GLCanvas::CommitHeightmapDrawStroke() {
    if (!m_heightmap_draw_dirty) return;
    m_heightmap_draw_dirty = false;
    if (m_heightmap_placement_dirty) RefreshObjectPlacementsFromHeightmap();
    m_heightmap_placement_dirty = false;
    NotifyHeightmapChanged(false);
    NotifyHeightmapTargetChanged();
}

void GLCanvas::ClearCurrentTilemap() {
    if (!IsLayerEditMode()) return;
    CancelLayerGesture();
    auto map = CurrentRoomMap();
    if (!map) {
        return;
    }
    bool any = false;
    for (int i = 0; i < map->GetWidth() * map->GetHeight(); ++i) {
        if (map->GetBlock(i, Tilemap3D::Layer::FG).value || map->GetBlock(i, Tilemap3D::Layer::BG).value) {
            any = true;
            break;
        }
    }
    if (!any) return;
    // ClearTilemap wipes both layers, so a blocks-only snapshot of the
    // current layer cannot undo it.
    CaptureUndoState(true);
    map->ClearTilemap();
    for (auto layer : {Tilemap3D::Layer::BG, Tilemap3D::Layer::FG}) {
        m_mapRenderer.InvalidateBlock(0, 0, layer);
        m_mapRenderer.InvalidateBlock(map->GetWidth() - 1, map->GetHeight() - 1, layer);
    }
    NotifyLayerBlockSelected();
    Refresh(false);
}

void GLCanvas::InsertSelectedTilemapRowBefore() {
    CancelLayerGesture();
    auto map = CurrentRoomMap();
    if (!map || !CanInsertSelectedTilemapRow()) {
        return;
    }
    // Row/column edits resize the map and shift both layers; capture a full
    // snapshot so undo can restore dimensions and the other layer. Insert a
    // blank row before the selection; the new row takes its index.
    CaptureUndoState(true);
    map->InsertTilemapRowAt(m_background_selected_x);
    SetSelectedCell(m_background_selected_x, m_background_selected_y);
    ReloadCurrentRoomMapView();
    NotifyLayerBlockSelected();
    Refresh();
}

void GLCanvas::InsertSelectedTilemapRowAfter() {
    CancelLayerGesture();
    auto map = CurrentRoomMap();
    if (!map || !CanInsertSelectedTilemapRow()) {
        return;
    }
    // Insert a blank row after the selection and move onto the new row.
    CaptureUndoState(true);
    map->InsertTilemapRowAt(m_background_selected_x + 1);
    SetSelectedCell(m_background_selected_x + 1, m_background_selected_y);
    ReloadCurrentRoomMapView();
    NotifyLayerBlockSelected();
    Refresh();
}

void GLCanvas::DeleteSelectedTilemapRow() {
    CancelLayerGesture();
    auto map = CurrentRoomMap();
    if (!map || !CanDeleteSelectedTilemapRow()) {
        return;
    }
    CaptureUndoState(true);
    map->DeleteTilemapRow(m_background_selected_x);
    // Keep the selection on the same column index; SetSelectedCell clamps it to
    // the shrunk map so a repeated delete targets a valid, highlighted row.
    SetSelectedCell(m_background_selected_x, m_background_selected_y);
    ReloadCurrentRoomMapView();
    NotifyLayerBlockSelected();
    Refresh();
}

void GLCanvas::InsertSelectedTilemapColumnBefore() {
    CancelLayerGesture();
    auto map = CurrentRoomMap();
    if (!map || !CanInsertSelectedTilemapColumn()) {
        return;
    }
    // Insert a blank column before the selection; the new column takes its index.
    CaptureUndoState(true);
    map->InsertTilemapColumnAt(m_background_selected_y);
    SetSelectedCell(m_background_selected_x, m_background_selected_y);
    ReloadCurrentRoomMapView();
    NotifyLayerBlockSelected();
    Refresh();
}

void GLCanvas::InsertSelectedTilemapColumnAfter() {
    CancelLayerGesture();
    auto map = CurrentRoomMap();
    if (!map || !CanInsertSelectedTilemapColumn()) {
        return;
    }
    // Insert a blank column after the selection and move onto the new column.
    CaptureUndoState(true);
    map->InsertTilemapColumnAt(m_background_selected_y + 1);
    SetSelectedCell(m_background_selected_x, m_background_selected_y + 1);
    ReloadCurrentRoomMapView();
    NotifyLayerBlockSelected();
    Refresh();
}

void GLCanvas::DeleteSelectedTilemapColumn() {
    CancelLayerGesture();
    auto map = CurrentRoomMap();
    if (!map || !CanDeleteSelectedTilemapColumn()) {
        return;
    }
    CaptureUndoState(true);
    map->DeleteTilemapColumn(m_background_selected_y);
    // Keep the selection on the same row index; SetSelectedCell clamps it to the
    // shrunk map so a repeated delete targets a valid, highlighted row.
    SetSelectedCell(m_background_selected_x, m_background_selected_y);
    ReloadCurrentRoomMapView();
    NotifyLayerBlockSelected();
    Refresh();
}
