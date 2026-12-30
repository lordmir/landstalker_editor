#include <rooms/gpu/GLCanvasLayerEditMode.h>

GLCanvasLayerEditMode::GLCanvasLayerEditMode(GLCanvas& canvas)
    : m_canvas(canvas)
{
}

bool GLCanvasLayerEditMode::HandleKeyDown(wxKeyEvent& evt)
{
    bool ctrl = evt.ControlDown();
    bool shift = evt.ShiftDown();

    const int key = evt.GetKeyCode();
    if (evt.AltDown() && !m_canvas.LayerDragActive()) return false;
    if (ctrl && key != ',' && key != '<' && key != '.' && key != '>' &&
        key != '+' && key != '=' && key != '-' && key != WXK_NUMPAD_ADD &&
        key != WXK_NUMPAD_SUBTRACT && key != 'C' && key != 'c') return false;
    if (m_canvas.LayerDragActive() && key != WXK_ESCAPE && (key < '1' || key > '4')) return false;
    switch (key) {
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
        case 'i':
        case 'I':
            m_canvas.m_background_show_block_ids = !m_canvas.m_background_show_block_ids;
            m_canvas.Refresh(false);
            return true;
        case 'h':
        case 'H':
            m_canvas.m_layer_heightmap_overlay = !m_canvas.m_layer_heightmap_overlay;
            m_canvas.Refresh(false);
            return true;
        case 'b':
        case 'B':
            if (m_canvas.m_editor_mode == GLCanvas::EditorMode::ForegroundLayer) {
                m_canvas.m_foreground_show_background_underlay = !m_canvas.m_foreground_show_background_underlay;
                m_canvas.Refresh(false);
            }
            return true;
        case WXK_ESCAPE:
            if (m_canvas.LayerDragActive()) {
                m_canvas.CancelLayerGesture();
            } else if (m_canvas.m_drawing_tool != GLCanvas::DrawingTool::Select) {
                m_canvas.SetDrawingTool(GLCanvas::DrawingTool::Select);
            } else {
                m_canvas.ClearEditSelection();
            }
            m_canvas.Refresh(false);
            return true;
        case 'c':
        case 'C':
            m_canvas.CopySelectedBackgroundBlock();
            m_canvas.Refresh(false);
            return true;
        case WXK_SPACE:
            m_canvas.PasteSelectedBackgroundBlock();
            m_canvas.Refresh(false);
            return true;
        case WXK_DELETE:
        case WXK_NUMPAD_DELETE:
            m_canvas.ClearSelectedLayerCells();
            return true;
        case ',':
        case '<':
            m_canvas.AdjustSelectedBlockId(ctrl ? -256 : (shift ? -16 : -1));
            return true;
        case '.':
        case '>':
            m_canvas.AdjustSelectedBlockId(ctrl ? 256 : (shift ? 16 : 1));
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
            if (!ctrl) return false;
            {
                int w = 0;
                int h = 0;
                m_canvas.GetClientSize(&w, &h);
                m_canvas.ChangeZoomStep(1, float(w) * 0.5f, float(h) * 0.5f);
            }
            m_canvas.Refresh(false);
            return true;
        case '-':
        case WXK_NUMPAD_SUBTRACT:
            if (!ctrl) return false;
            {
                int w = 0;
                int h = 0;
                m_canvas.GetClientSize(&w, &h);
                m_canvas.ChangeZoomStep(-1, float(w) * 0.5f, float(h) * 0.5f);
            }
            m_canvas.Refresh(false);
            return true;
    }

    return false;
}

void GLCanvasLayerEditMode::HandleMouseMove(const wxMouseEvent& evt)
{
    int x = -1, y = -1;
    const bool hover = m_canvas.BackgroundCellAt(evt.GetPosition(), x, y);
    const bool changed = hover != m_canvas.m_background_has_hover ||
        (hover && (x != m_canvas.m_background_hover_x || y != m_canvas.m_background_hover_y));
    m_canvas.m_background_has_hover = hover;
    m_canvas.m_background_hover_x = x;
    m_canvas.m_background_hover_y = y;
    if (changed) m_canvas.UpdateStatusBar();

    int drag_x = x, drag_y = y;
    const bool shape = m_canvas.m_layer_dragging_select || m_canvas.m_layer_dragging_line;
    const bool has_drag_cell = hover || (shape && m_canvas.BackgroundVirtualCellAt(evt.GetPosition(), drag_x, drag_y));
    const bool drag_changed = shape && has_drag_cell &&
        (drag_x != m_canvas.m_layer_drag_cell_x || drag_y != m_canvas.m_layer_drag_cell_y ||
         (m_canvas.m_layer_dragging_line && (evt.ShiftDown() != m_canvas.m_layer_drag_shift ||
                                            evt.AltDown() != m_canvas.m_layer_drag_alt)));
    if (!changed && !drag_changed) return;
    m_canvas.m_layer_drag_cell_x = drag_x;
    m_canvas.m_layer_drag_cell_y = drag_y;
    m_canvas.m_layer_drag_shift = evt.ShiftDown();
    m_canvas.m_layer_drag_alt = evt.AltDown();
    if (m_canvas.m_layer_dragging_selection_move && m_canvas.m_background_has_hover) {
        m_canvas.UpdateLayerSelectionMoveDrag(m_canvas.m_background_hover_x, m_canvas.m_background_hover_y);
    } else if (m_canvas.m_layer_dragging_line && has_drag_cell) {
        m_canvas.UpdateLayerLineDrag(drag_x, drag_y, evt.ShiftDown(), evt.AltDown());
    } else if (m_canvas.m_layer_dragging_select && has_drag_cell) {
        m_canvas.UpdateLayerSelectionDrag(drag_x, drag_y);
    } else if (m_canvas.m_layer_dragging_draw) {
        ContinueStroke(x, y);
    }
    m_canvas.SetCursor(wxCursor(
        m_canvas.m_drawing_tool == GLCanvas::DrawingTool::Select &&
        !evt.ShiftDown() && !evt.ControlDown() &&
        m_canvas.m_background_has_hover &&
        m_canvas.IsLayerCellSelected(m_canvas.m_background_hover_x, m_canvas.m_background_hover_y) ?
        wxCURSOR_HAND : wxCURSOR_ARROW));
    m_canvas.Refresh(false);
}

void GLCanvasLayerEditMode::ContinueStroke(int x, int y)
{
    auto& last_x = m_canvas.m_layer_last_draw_x;
    auto& last_y = m_canvas.m_layer_last_draw_y;
    if (x == last_x && y == last_y) return;
    if (x >= 0 && y >= 0) {
        if (m_canvas.m_drawing_tool == GLCanvas::DrawingTool::Stamp) {
            m_canvas.ApplyLayerStampAt(x, y);
        } else if (last_x < 0 || last_y < 0) {
            m_canvas.PasteBackgroundBlockAt(x, y);
        } else {
            // wx can coalesce motion events. Fill gaps between pencil samples.
            for (const auto& cell : m_canvas.BuildHeightmapLineCells(last_x, last_y, x, y))
                m_canvas.PasteBackgroundBlockAt(cell.first, cell.second);
        }
    }
    last_x = x;
    last_y = y;
}

void GLCanvasLayerEditMode::HandleLeftDown(const wxMouseEvent& evt)
{
    int x, y;
    if (m_canvas.m_dragging_pan || m_canvas.LayerDragActive() ||
        !m_canvas.BackgroundCellAt(evt.GetPosition(), x, y)) return;
    m_canvas.m_background_has_hover = true;
    m_canvas.m_background_hover_x = m_canvas.m_layer_drag_cell_x = x;
    m_canvas.m_background_hover_y = m_canvas.m_layer_drag_cell_y = y;
    m_canvas.m_layer_drag_shift = evt.ShiftDown();
    m_canvas.m_layer_drag_alt = evt.AltDown();

    if (m_canvas.m_drawing_tool == GLCanvas::DrawingTool::Draw) {
        m_canvas.m_layer_dragging_draw = true;
        m_canvas.m_layer_last_draw_x = x;
        m_canvas.m_layer_last_draw_y = y;
        m_canvas.PasteBackgroundBlockAt(x, y);
    } else if (m_canvas.m_drawing_tool == GLCanvas::DrawingTool::FloodFill) {
        m_canvas.ApplyLayerFloodFillAt(x, y);
    } else if (m_canvas.m_drawing_tool == GLCanvas::DrawingTool::Stamp) {
        m_canvas.m_layer_stamp_source = m_canvas.BuildLayerStampCells(
            m_canvas.m_layer_selection_anchor_x, m_canvas.m_layer_selection_anchor_y);
        if (m_canvas.m_layer_stamp_source.empty()) return;
        m_canvas.m_layer_dragging_draw = true;
        m_canvas.m_layer_last_draw_x = x;
        m_canvas.m_layer_last_draw_y = y;
        m_canvas.ApplyLayerStampAt(x, y);
    } else if (m_canvas.m_drawing_tool == GLCanvas::DrawingTool::Line ||
               m_canvas.m_drawing_tool == GLCanvas::DrawingTool::FilledRect ||
               m_canvas.m_drawing_tool == GLCanvas::DrawingTool::OutlineRect ||
               m_canvas.m_drawing_tool == GLCanvas::DrawingTool::FilledCircle ||
               m_canvas.m_drawing_tool == GLCanvas::DrawingTool::OutlineCircle) {
        m_canvas.BeginLayerLineDrag(x, y, evt.ShiftDown(), evt.AltDown());
    } else if (m_canvas.m_drawing_tool == GLCanvas::DrawingTool::Select &&
               !evt.ShiftDown() && !evt.ControlDown() &&
               m_canvas.IsLayerCellSelected(x, y)) {
        m_canvas.BeginLayerSelectionMoveDrag(x, y);
    } else {
        m_canvas.BeginLayerSelectionDrag(x, y, evt.ShiftDown(), evt.ControlDown(), evt.AltDown());
    }

    if (m_canvas.LayerDragActive() && !m_canvas.HasCapture()) {
        m_canvas.CaptureMouse();
    }
    m_canvas.Refresh(false);
}

void GLCanvasLayerEditMode::HandleLeftUp(const wxMouseEvent& evt)
{
    if (!m_canvas.LayerDragActive()) return;
    HandleMouseMove(evt);
    if (m_canvas.m_layer_dragging_select) m_canvas.FinishLayerSelectionDrag();
    if (m_canvas.m_layer_dragging_draw) m_canvas.CommitLayerDrawStroke();
    if (m_canvas.m_layer_dragging_selection_move) m_canvas.CommitLayerSelectionMoveDrag();
    if (m_canvas.m_layer_dragging_line) m_canvas.CommitLayerLineDrag();
    m_canvas.m_layer_dragging_select = false;
    m_canvas.m_layer_dragging_draw = false;
    m_canvas.m_layer_dragging_selection_move = false;
    m_canvas.m_layer_dragging_line = false;
    m_canvas.m_layer_last_draw_x = -1;
    m_canvas.m_layer_last_draw_y = -1;
    if (m_canvas.HasCapture()) {
        m_canvas.ReleaseMouse();
    }
    m_canvas.Refresh(false);
}

void GLCanvasLayerEditMode::HandleRightDown(const wxMouseEvent& evt)
{
    if (m_canvas.LayerDragActive()) {
        m_canvas.CancelLayerGesture();
        return;
    }
    if (m_canvas.m_dragging_pan) return;
    int x = -1;
    int y = -1;
    if (m_canvas.BackgroundCellAt(evt.GetPosition(), x, y)) {
        m_canvas.CopyBackgroundBlockAt(x, y);
        if (m_canvas.m_drawing_tool == GLCanvas::DrawingTool::Select)
            m_canvas.SetDrawingTool(GLCanvas::DrawingTool::Draw);
    }
    m_canvas.Refresh(false);
}

void GLCanvasLayerEditMode::HandleMouseLeave(const wxMouseEvent& /*evt*/)
{
    if (m_canvas.m_layer_dragging_select || m_canvas.m_layer_dragging_draw ||
        m_canvas.m_layer_dragging_selection_move || m_canvas.m_layer_dragging_line ||
        m_canvas.m_dragging_pan) {
        return;
    }
    if (!m_canvas.m_background_has_hover) return;
    m_canvas.m_background_has_hover = false;
    m_canvas.SetCursor(wxCursor(wxCURSOR_ARROW));
    m_canvas.UpdateStatusBar();
    m_canvas.Refresh(false);
}

void GLCanvasLayerEditMode::Render(int width, int height)
{
    if (m_canvas.m_editor_mode == GLCanvas::EditorMode::BackgroundLayer) {
        m_canvas.m_mapRenderer.RenderBackgroundOnly();
        if (m_canvas.m_layer_priority_highlight) {
            m_canvas.m_mapRenderer.RenderPriorityHighlight(m_canvas.CurrentEditLayer(), 1.0f, 0.0f, 0.0f, 0.42f);
        }
    } else {
        if (m_canvas.m_foreground_show_background_underlay) {
            m_canvas.m_mapRenderer.RenderBackgroundWithOpacity(0.25f);
        }
        m_canvas.m_mapRenderer.RenderForegroundOnly();
        if (m_canvas.m_layer_priority_highlight) {
            m_canvas.m_mapRenderer.RenderPriorityHighlight(m_canvas.CurrentEditLayer(), 0.0f, 0.95f, 1.0f, 0.42f);
        }
    }

    if (m_canvas.m_layer_heightmap_overlay) {
        m_canvas.m_heightmapRenderer.RenderOverlay(0.55f);
    }

    const auto layer = m_canvas.CurrentEditLayer();
    const auto map = m_canvas.CurrentRoomMap();
    const float zoom = m_canvas.ZoomFactor();
    std::vector<MapRenderer::BlockPreview> previews;
    auto preview = [&](int x, int y, uint16_t block) {
        if (!map || x < 0 || y < 0 || x >= map->GetWidth() || y >= map->GetHeight()) return;
        const float left = (32 * (x - y) + (layer == Landstalker::Tilemap3D::Layer::FG ? 480 : 512)) * zoom + m_canvas.m_cam_x;
        const float top = (16 * (x + y) + 100) * zoom + m_canvas.m_cam_y;
        if (left >= width || top >= height || left + 32 * zoom <= 0 || top + 32 * zoom <= 0) return;
        if (map->GetBlock(y * map->GetWidth() + x, layer).value != block)
            previews.push_back({x, y, block});
    };
    const auto tool = m_canvas.m_drawing_tool;
    const auto block = m_canvas.m_background_clipboard_block_id;
    if (m_canvas.m_layer_dragging_selection_move) {
        for (const auto& [source, value] : m_canvas.m_layer_selection_move_values)
            preview(source.first + m_canvas.m_layer_selection_move_delta_x,
                    source.second + m_canvas.m_layer_selection_move_delta_y, value);
    } else if (m_canvas.m_layer_dragging_line && m_canvas.m_background_clipboard_valid) {
        for (const auto& [x, y] : m_canvas.m_layer_line_preview_cells) preview(x, y, block);
    } else if (!m_canvas.m_layer_dragging_draw &&
               (m_canvas.m_background_has_hover || m_canvas.m_background_has_selection)) {
        const int x = m_canvas.m_background_has_hover ? m_canvas.m_background_hover_x : m_canvas.m_background_selected_x;
        const int y = m_canvas.m_background_has_hover ? m_canvas.m_background_hover_y : m_canvas.m_background_selected_y;
        if (tool == GLCanvas::DrawingTool::Stamp) {
            for (const auto& [cell, value] : m_canvas.BuildLayerStampCells(x, y))
                preview(cell.first, cell.second, value);
        } else if (m_canvas.m_background_clipboard_valid) {
            if (tool == GLCanvas::DrawingTool::Draw) preview(x, y, block);
            if (tool == GLCanvas::DrawingTool::FloodFill) {
                for (const auto& [cx, cy] : m_canvas.BuildLayerFloodFillCells(x, y)) preview(cx, cy, block);
            }
        }
    }
    const bool pencil = tool == GLCanvas::DrawingTool::Draw;
    m_canvas.m_mapRenderer.RenderBlockPreviews(previews, layer, pencil ? 0.45f : 0.42f,
                                               pencil && m_canvas.m_layer_priority_highlight);

    m_canvas.RenderBackgroundEditorOverlay(width, height);
    m_canvas.SwapBuffers();
    m_canvas.RecordRenderedFrame();
}
