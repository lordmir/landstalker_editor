#include <rooms/gpu/GLCanvasHeightmapMode.h>
#include <rooms/gpu/HeightmapEditing.h>

#include <algorithm>
#include <array>
#include <iterator>

namespace {
static constexpr std::array<uint8_t, 4> kRestrictionCycle = {0x0, 0x2, 0x4, 0x6};
}

GLCanvasHeightmapMode::GLCanvasHeightmapMode(GLCanvas& canvas)
    : m_canvas(canvas)
{
}

uint8_t GLCanvasHeightmapMode::SelectedRestriction() const
{
    return static_cast<uint8_t>((m_canvas.SelectedHeightmapCellValue() >> 12) & 0x0F);
}

void GLCanvasHeightmapMode::AdjustSelectedHeightmapType(int delta)
{
    uint16_t value = m_canvas.SelectedHeightmapCellValue();
    int type = std::clamp(static_cast<int>(value & 0x00FF) + delta, 0, 0xFF);
    m_canvas.SetSelectedHeightmapType(static_cast<uint8_t>(type));
}

void GLCanvasHeightmapMode::AdjustSelectedHeightmapRestriction(int delta)
{
    uint16_t value = m_canvas.SelectedHeightmapCellValue();
    int restriction = std::clamp(static_cast<int>((value >> 12) & 0x0F) + delta, 0, 0x0F);
    m_canvas.EditHeightmapFields(static_cast<uint16_t>(restriction << 12), 0xf000);
}

void GLCanvasHeightmapMode::CycleSelectedHeightmapRestriction(int direction)
{
    uint8_t current = SelectedRestriction() & 0x06;
    auto it = std::find(kRestrictionCycle.begin(), kRestrictionCycle.end(), current);
    int index = it == kRestrictionCycle.end() ? 0 : static_cast<int>(std::distance(kRestrictionCycle.begin(), it));
    index = (index + direction + static_cast<int>(kRestrictionCycle.size())) % static_cast<int>(kRestrictionCycle.size());

    m_canvas.EditHeightmapFields(static_cast<uint16_t>(kRestrictionCycle[index] << 12), 0x6000);
}

bool GLCanvasHeightmapMode::HandleKeyDown(wxKeyEvent& evt)
{
    const int key = evt.GetKeyCode();
    if (key != WXK_ESCAPE && (evt.AltDown() || evt.ControlDown())) return false;
    if (m_canvas.HeightmapDragActive() && key != WXK_ESCAPE && (key < '1' || key > '4')) return false;
    const bool shift = evt.ShiftDown();

    if (shift) {
        // Shift+1..4 apply view presets: flat, raised, full-height, and
        // full-height with the tilemap drawn underneath.
        auto apply_view_preset = [this](float z_scale, bool tilemap_underlay) {
            m_canvas.SetHeightmapZScale(z_scale);
            m_canvas.m_heightmap_tilemap_underlay = tilemap_underlay;
            m_canvas.Refresh(false);
            return true;
        };
        switch (evt.GetKeyCode()) {
            case '1':
                return apply_view_preset(0.0f, false);
            case '2':
                return apply_view_preset(0.5f, false);
            case '3':
                return apply_view_preset(1.0f, false);
            case '4':
                return apply_view_preset(1.0f, true);
        }
    }

    switch (evt.GetKeyCode()) {
        case '1':
            m_canvas.SetEditorMode(GLCanvas::EditorMode::Room);
            return true;
        case '2':
            m_canvas.SetEditorMode(GLCanvas::EditorMode::Heightmap);
            return true;
        case '3':
            m_canvas.SetEditorMode(GLCanvas::EditorMode::BackgroundLayer);
            return true;
        case '4':
            m_canvas.SetEditorMode(GLCanvas::EditorMode::ForegroundLayer);
            return true;
        case WXK_ESCAPE:
            if (m_canvas.HeightmapDragActive()) {
                m_canvas.EndHeightmapGesture();
            } else if (m_canvas.IsHeightmapPreviewTool()) {
                m_canvas.SetDrawingTool(GLCanvas::DrawingTool::Select);
            } else {
                m_canvas.ClearEditSelection();
            }
            m_canvas.Refresh(false);
            return true;
        case 'b':
        case 'B':
            m_canvas.m_heightmap_tilemap_underlay = !m_canvas.m_heightmap_tilemap_underlay;
            m_canvas.Refresh(false);
            return true;
        case '[':
        case '{':
            AdjustSelectedHeightmapType(-1);
            return true;
        case ']':
        case '}':
            AdjustSelectedHeightmapType(1);
            return true;
        case ',':
        case '<':
            AdjustSelectedHeightmapRestriction(-1);
            return true;
        case '.':
        case '>':
            AdjustSelectedHeightmapRestriction(1);
            return true;
        case 'r':
        case 'R':
            CycleSelectedHeightmapRestriction(-1);
            return true;
        case 'f':
        case 'F':
            CycleSelectedHeightmapRestriction(1);
            return true;
        case WXK_PAGEUP:
            m_canvas.AdjustSelectedHeightmapHeight(1);
            return true;
        case WXK_PAGEDOWN:
            m_canvas.AdjustSelectedHeightmapHeight(-1);
            return true;
        case WXK_DELETE:
        case WXK_NUMPAD_DELETE:
            m_canvas.ClearSelectedHeightmapCells();
            return true;
        case 'c':
        case 'C':
            m_canvas.CopySelectedHeightmapCell();
            m_canvas.Refresh(false);
            return true;
        case WXK_SPACE:
            m_canvas.PasteSelectedHeightmapCell();
            m_canvas.Refresh(false);
            return true;
        case 'w':
        case 'W':
            m_canvas.MoveBackgroundSelection(0, -1);
            m_canvas.Refresh(false);
            return true;
        case 'a':
        case 'A':
            m_canvas.MoveBackgroundSelection(-1, 0);
            m_canvas.Refresh(false);
            return true;
        case 's':
        case 'S':
            m_canvas.MoveBackgroundSelection(0, 1);
            m_canvas.Refresh(false);
            return true;
        case 'd':
        case 'D':
            m_canvas.MoveBackgroundSelection(1, 0);
            m_canvas.Refresh(false);
            return true;
        case WXK_LEFT:
            m_canvas.PanCameraByStep(1, 0);
            m_canvas.Refresh(false);
            return true;
        case WXK_RIGHT:
            m_canvas.PanCameraByStep(-1, 0);
            m_canvas.Refresh(false);
            return true;
        case WXK_UP:
            m_canvas.PanCameraByStep(0, 1);
            m_canvas.Refresh(false);
            return true;
        case WXK_DOWN:
            m_canvas.PanCameraByStep(0, -1);
            m_canvas.Refresh(false);
            return true;
        case '+':
        case '=':
        case WXK_NUMPAD_ADD:
            m_canvas.AdjustHeightmapZScale(1);
            return true;
        case '-':
        case WXK_NUMPAD_SUBTRACT:
            m_canvas.AdjustHeightmapZScale(-1);
            return true;
    }

    return false;
}

void GLCanvasHeightmapMode::HandleMouseMove(const wxMouseEvent& evt)
{
    const int old_x = m_canvas.m_heightmapRenderer.GetHoverX();
    const int old_y = m_canvas.m_heightmapRenderer.GetHoverY();
    int x = -1, y = -1;
    const bool hit = m_canvas.HeightmapCellAt(evt.GetPosition(), x, y);
    const bool changed = old_x != x || old_y != y;
    const bool shape = m_canvas.m_heightmap_dragging_select || m_canvas.m_heightmap_dragging_line;
    const bool valid = hit || (shape && m_canvas.HeightmapVirtualCellAt(evt.GetPosition(), x, y));
    const bool drag_changed = shape && valid &&
        (m_canvas.m_heightmap_drag_x != x || m_canvas.m_heightmap_drag_y != y ||
         (m_canvas.m_heightmap_dragging_line && m_canvas.m_heightmap_drag_shift != evt.ShiftDown()));
    if (!changed && !drag_changed) return;
    m_canvas.m_heightmap_drag_x = x;
    m_canvas.m_heightmap_drag_y = y;
    m_canvas.m_heightmap_drag_shift = evt.ShiftDown();
    if (valid) {
        if (m_canvas.m_heightmap_dragging_select) {
            m_canvas.UpdateHeightmapSelectionDrag(x, y);
        } else if (m_canvas.m_heightmap_dragging_selection_move) {
            m_canvas.UpdateHeightmapSelectionMoveDrag(x, y);
        } else if (m_canvas.m_heightmap_dragging_line) {
            m_canvas.UpdateHeightmapLineDrag(x, y, evt.ShiftDown());
        }
    }
    if (m_canvas.m_heightmap_dragging_draw) ContinueStroke(x, y);
    m_canvas.SetCursor(wxCursor(
        m_canvas.m_drawing_tool == GLCanvas::DrawingTool::Select && hit &&
        !evt.ShiftDown() && !evt.ControlDown() &&
        m_canvas.IsHeightmapCellSelected(x, y) ? wxCURSOR_HAND : wxCURSOR_ARROW));
    m_canvas.UpdateStatusBar();
    m_canvas.Refresh(false);
}

void GLCanvasHeightmapMode::ContinueStroke(int x, int y)
{
    auto& last_x = m_canvas.m_heightmap_last_draw_x;
    auto& last_y = m_canvas.m_heightmap_last_draw_y;
    if (x == last_x && y == last_y) return;
    if (x >= 0 && y >= 0) {
        if (m_canvas.m_drawing_tool == GLCanvas::DrawingTool::Stamp) {
            m_canvas.ApplyHeightmapStampAt(x, y);
        } else if (auto map = m_canvas.CurrentRoomMap(); map && m_canvas.m_heightmap_clipboard_valid) {
            if (last_x < 0 || last_y < 0) {
                m_canvas.WriteHeightmapCell(*map, x, y, m_canvas.m_heightmap_clipboard_cell);
            } else {
                for (const auto& [cx, cy] : m_canvas.BuildHeightmapLineCells(last_x, last_y, x, y))
                    m_canvas.WriteHeightmapCell(*map, cx, cy, m_canvas.m_heightmap_clipboard_cell);
            }
        }
    }
    last_x = x;
    last_y = y;
}

void GLCanvasHeightmapMode::HandleLeftDown(const wxMouseEvent& evt)
{
    int x = -1;
    int y = -1;
    if (m_canvas.m_dragging_pan || m_canvas.HeightmapDragActive() ||
        !m_canvas.HeightmapCellAt(evt.GetPosition(), x, y)) return;
    m_canvas.m_heightmap_drag_x = x;
    m_canvas.m_heightmap_drag_y = y;
    m_canvas.m_heightmap_drag_shift = evt.ShiftDown();

    if (m_canvas.m_drawing_tool == GLCanvas::DrawingTool::Select &&
        !evt.ShiftDown() && !evt.ControlDown() &&
        m_canvas.IsHeightmapCellSelected(x, y)) {
        m_canvas.BeginHeightmapSelectionMoveDrag(x, y);
    } else if (m_canvas.m_drawing_tool == GLCanvas::DrawingTool::Draw ||
               m_canvas.m_drawing_tool == GLCanvas::DrawingTool::Stamp) {
        if (m_canvas.m_drawing_tool == GLCanvas::DrawingTool::Stamp) {
            m_canvas.m_heightmap_stamp_source = m_canvas.BuildHeightmapStampCells(
                m_canvas.PrimaryHeightmapCellX(), m_canvas.PrimaryHeightmapCellY());
            if (m_canvas.m_heightmap_stamp_source.empty()) return;
        }
        m_canvas.m_heightmap_dragging_draw = true;
        ContinueStroke(x, y);
    } else if (m_canvas.m_drawing_tool == GLCanvas::DrawingTool::FloodFill) {
        m_canvas.ApplyHeightmapFloodFillAt(x, y);
    } else if (m_canvas.IsHeightmapShapeTool()) {
        m_canvas.BeginHeightmapLineDrag(x, y, evt.ShiftDown());
    } else {
        m_canvas.BeginHeightmapSelectionDrag(x, y, evt.ShiftDown(), evt.ControlDown());
    }
    if (m_canvas.HeightmapDragActive() && !m_canvas.HasCapture()) {
        m_canvas.CaptureMouse();
    }
    m_canvas.UpdateStatusBar();
    m_canvas.Refresh(false);
}

void GLCanvasHeightmapMode::HandleLeftUp(const wxMouseEvent& evt)
{
    if (!m_canvas.HeightmapDragActive()) return;
    // A stroke may have raised the cell under the pointer. Do not pick
    // through to a different cell on a stationary button release.
    if (evt.GetPosition() != m_canvas.m_last_mouse_pos || m_canvas.m_heightmap_dragging_line)
        HandleMouseMove(evt);
    if (m_canvas.m_heightmap_dragging_select) m_canvas.FinishHeightmapSelectionDrag();
    if (m_canvas.m_heightmap_dragging_line) m_canvas.CommitHeightmapLineDrag();
    if (m_canvas.m_heightmap_dragging_selection_move) m_canvas.CommitHeightmapSelectionMoveDrag();
    if (m_canvas.m_heightmap_dragging_draw) m_canvas.CommitHeightmapDrawStroke();
    m_canvas.ResetHeightmapEditState();
    if (m_canvas.HasCapture()) m_canvas.ReleaseMouse();
    m_canvas.UpdateStatusBar();
    m_canvas.Refresh(false);
}

void GLCanvasHeightmapMode::HandleRightDown(const wxMouseEvent& evt)
{
    if (m_canvas.HeightmapDragActive()) {
        m_canvas.EndHeightmapGesture();
        return;
    }
    int x, y;
    if (m_canvas.m_dragging_pan || !m_canvas.HeightmapCellAt(evt.GetPosition(), x, y)) return;
    m_canvas.CopyHeightmapCellAt(x, y);
    if (m_canvas.m_drawing_tool == GLCanvas::DrawingTool::Select)
        m_canvas.SetDrawingTool(GLCanvas::DrawingTool::Draw);
    m_canvas.Refresh(false);
}

void GLCanvasHeightmapMode::HandleMouseLeave(const wxMouseEvent& /*evt*/)
{
    if (m_canvas.m_heightmap_dragging_select || m_canvas.m_heightmap_dragging_draw ||
        m_canvas.m_heightmap_dragging_line || m_canvas.m_heightmap_dragging_selection_move ||
        m_canvas.m_dragging_pan) {
        return;
    }
    m_canvas.m_heightmapRenderer.ClearHover();
    m_canvas.m_background_has_hover = false;
    m_canvas.SetCursor(wxCursor(wxCURSOR_ARROW));
    m_canvas.UpdateStatusBar();
    m_canvas.Refresh(false);
}

void GLCanvasHeightmapMode::Render(int width, int height)
{
    const auto map = m_canvas.CurrentRoomMap();
    std::shared_ptr<Landstalker::Tilemap3D> preview;
    std::vector<std::pair<int, int>> cells;
    if (map && !m_canvas.m_heightmap_dragging_draw) {
        // Share one set of targets between the surface and its outlines.
        auto put = [&](int x, int y, uint16_t value, bool outline = true) {
            if (x < 0 || y < 0 || x >= map->GetHeightmapWidth() || y >= map->GetHeightmapHeight()) return;
            if (outline) cells.emplace_back(x, y);
            if (!preview && map->GetHeightmapCell({x, y}) == value) return;
            if (!preview) preview = std::make_shared<Landstalker::Tilemap3D>(*map);
            preview->SetHeightmapCell({x, y}, value);
        };
        const int x = m_canvas.m_heightmapRenderer.GetHoverX();
        const int y = m_canvas.m_heightmapRenderer.GetHoverY();
        const auto brush = m_canvas.m_heightmap_clipboard_cell;
        if (m_canvas.m_heightmap_dragging_selection_move) {
            const int dx = m_canvas.m_heightmap_selection_move_delta_x;
            const int dy = m_canvas.m_heightmap_selection_move_delta_y;
            for (const auto& [source, value] : m_canvas.m_heightmap_selection_move_values) {
                if (!m_canvas.IsHeightmapCellSelected(source.first - dx, source.second - dy))
                    put(source.first, source.second, GLCanvas::kClearedHeightmapCell, false);
                put(source.first + dx, source.second + dy, value);
            }
        } else if (m_canvas.m_heightmap_dragging_line && m_canvas.m_heightmap_clipboard_valid) {
            for (const auto& [cx, cy] : m_canvas.m_heightmap_line_preview_cells) put(cx, cy, brush);
        } else if (x >= 0 && y >= 0) {
            if (m_canvas.m_drawing_tool == GLCanvas::DrawingTool::Stamp) {
                for (const auto& [cell, value] : m_canvas.BuildHeightmapStampCells(x, y))
                    put(cell.first, cell.second, value);
            } else if (m_canvas.IsHeightmapBrushTool() && m_canvas.m_heightmap_clipboard_valid) {
                if (m_canvas.m_drawing_tool == GLCanvas::DrawingTool::FloodFill) {
                    for (const auto& [cx, cy] : HeightmapEditing::FloodFillCells(*map, x, y, brush)) put(cx, cy, brush);
                } else put(x, y, brush);
            }
        }
    }

    if (m_canvas.m_heightmap_tilemap_underlay) {
        m_canvas.m_mapRenderer.RenderBackgroundWithOpacity(0.35f);
        m_canvas.m_mapRenderer.RenderForegroundWithOpacity(0.35f);
    }
    if (preview) m_canvas.m_heightmapRenderer.SetPreviewMap(preview);
    const float zoom = m_canvas.ZoomFactor();
    const HeightmapRenderer::Bounds bounds{
        -m_canvas.m_cam_x / zoom, -m_canvas.m_cam_y / zoom,
        (width - m_canvas.m_cam_x) / zoom, (height - m_canvas.m_cam_y) / zoom
    };
    m_canvas.m_heightmapRenderer.Render(1.0f, &bounds);
    if (preview) m_canvas.m_heightmapRenderer.ClearPreviewMap();
    if (map) m_canvas.RenderHeightmapEditorOverlay(width, height, cells, preview ? *preview : *map);
    m_canvas.SwapBuffers();
    m_canvas.RecordRenderedFrame();
}
