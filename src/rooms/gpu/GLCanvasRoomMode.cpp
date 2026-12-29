#include <rooms/gpu/GLCanvasRoomMode.h>
#include <rooms/gpu/GLCanvasEntityEditor.h>
#include <rooms/gpu/GLCanvasObjectCoordinator.h>
#include <rooms/gpu/GLCanvasObjectSupport.h>
#include <rooms/gpu/GLCanvasDoorEditor.h>
#include <rooms/gpu/GLCanvasTileSwapEditor.h>
#include <rooms/gpu/GLCanvasWarpEditor.h>

#include <algorithm>
#include <cmath>
#include <set>
#include <vector>

namespace {

// Cycles opacity through 1.0 -> 0.5 -> 0.0 -> 1.0, snapping any intermediate
// value the slider may have set to the next step down.
float NextOpacityStep(float current)
{
    if (current > 0.75f) {
        return 0.5f;
    }
    if (current > 0.25f) {
        return 0.0f;
    }
    return 1.0f;
}

struct EntityBounds {
    float min_x;
    float min_y;
    float max_x;
    float max_y;
    float min_z;
    float max_z;
};

EntityBounds GetEntityBounds(const SpriteInstance& inst)
{
    float center_x = inst.map_x + inst.hitbox_offset;
    float center_y = inst.map_y + inst.hitbox_offset;
    float half_base = inst.hitbox_base * 0.5f;
    return {
        center_x - half_base,
        center_y - half_base,
        center_x + half_base,
        center_y + half_base,
        inst.map_z,
        inst.map_z + std::max(inst.hitbox_height, 0.125f)
    };
}

std::set<uint32_t> FindCollidedEntities(const std::vector<SpriteInstance>& instances)
{
    constexpr float epsilon = 0.001f;
    std::set<uint32_t> collided;
    for (std::size_t i = 0; i < instances.size(); ++i) {
        EntityBounds lhs = GetEntityBounds(instances[i]);
        for (std::size_t j = i + 1; j < instances.size(); ++j) {
            EntityBounds rhs = GetEntityBounds(instances[j]);
            bool overlap =
                lhs.min_x < rhs.max_x - epsilon &&
                lhs.max_x > rhs.min_x + epsilon &&
                lhs.min_y < rhs.max_y - epsilon &&
                lhs.max_y > rhs.min_y + epsilon &&
                lhs.min_z < rhs.max_z - epsilon &&
                lhs.max_z > rhs.min_z + epsilon;
            if (overlap) {
                collided.insert(instances[i].instance_id);
                collided.insert(instances[j].instance_id);
            }
        }
    }
    return collided;
}

}  // namespace

GLCanvasRoomMode::GLCanvasRoomMode(GLCanvas& canvas)
    : m_canvas(canvas)
{
}

bool GLCanvasRoomMode::HandleKeyDown(wxKeyEvent& evt)
{
    uint16_t room_count = m_canvas.m_gd->GetRoomData()->GetRoomCount();
    bool ctrl = evt.ControlDown();
    bool shift = evt.ShiftDown();
    bool alt = evt.AltDown();

    int unicode_key = evt.GetUnicodeKey();
    if (unicode_key == '[' || unicode_key == '{') {
        if (m_canvas.m_selected_tileswap_region_idx >= 0) {
            m_canvas.CycleSelectedTileSwapId(-1);
        } else {
            m_canvas.ReorderSelectedObject(-1);
        }
        m_canvas.Refresh();
        return true;
    }
    if (unicode_key == ']' || unicode_key == '}') {
        if (m_canvas.m_selected_tileswap_region_idx >= 0) {
            m_canvas.CycleSelectedTileSwapId(1);
        } else {
            m_canvas.ReorderSelectedObject(1);
        }
        m_canvas.Refresh();
        return true;
    }

    switch (evt.GetKeyCode()) {
        case '1':
            if (!shift) {
                m_canvas.SetEditorMode(GLCanvas::EditorMode::Room);
                m_canvas.Refresh();
                return true;
            }
            break;
        case '2':
            if (!shift) {
                m_canvas.SetEditorMode(GLCanvas::EditorMode::Heightmap);
                m_canvas.Refresh();
                return true;
            }
            break;
        case '3':
            if (!shift) {
                m_canvas.SetEditorMode(GLCanvas::EditorMode::BackgroundLayer);
                m_canvas.Refresh();
                return true;
            }
            break;
        case '4':
            if (!shift) {
                m_canvas.SetEditorMode(GLCanvas::EditorMode::ForegroundLayer);
                m_canvas.Refresh();
                return true;
            }
            break;
        case WXK_F4:
            if (alt) {
                auto* f = wxDynamicCast(m_canvas.GetParent(), wxFrame);
                if (f) {
                    f->Close();
                }
            }
            break;
        case WXK_ESCAPE:
            if (m_canvas.HasPendingObjectAdd()) {
                m_canvas.CancelPendingObjectAdd();
                return true;
            }
            if (m_canvas.m_dragging_entity || m_canvas.m_dragging_warp ||
                m_canvas.m_dragging_door || m_canvas.m_dragging_tileswap_region) {
                return true;
            }
            GLCanvasObjectCoordinator(m_canvas).ClearSelection();
            break;
        case WXK_RETURN:
            if (!m_canvas.m_dragging_entity && !m_canvas.m_dragging_warp &&
                !m_canvas.m_dragging_door && !m_canvas.m_dragging_tileswap_region &&
                !m_canvas.HasPendingObjectAdd()) {
                GLCanvasObjectCoordinator(m_canvas).OpenSelectedProperties();
            }
            break;
        case WXK_LEFT:
            m_canvas.PanCameraByStep(1, 0);
            break;
        case WXK_RIGHT:
            m_canvas.PanCameraByStep(-1, 0);
            break;
        case WXK_UP:
            m_canvas.PanCameraByStep(0, 1);
            break;
        case WXK_DOWN:
            m_canvas.PanCameraByStep(0, -1);
            break;
        case WXK_PAGEUP:
            if (!m_canvas.HasPendingObjectAdd() && !m_canvas.m_dragging_entity &&
                !m_canvas.m_dragging_warp && !m_canvas.m_dragging_door &&
                !m_canvas.m_dragging_tileswap_region) {
                m_canvas.NavigateToRoom((m_canvas.m_current_room + 1) % room_count);
            }
            break;
        case WXK_PAGEDOWN:
            if (!m_canvas.HasPendingObjectAdd() && !m_canvas.m_dragging_entity &&
                !m_canvas.m_dragging_warp && !m_canvas.m_dragging_door &&
                !m_canvas.m_dragging_tileswap_region) {
                m_canvas.NavigateToRoom(m_canvas.m_current_room > 0 ? m_canvas.m_current_room - 1 : room_count - 1);
            }
            break;
        case WXK_TAB:
            if (!m_canvas.HasPendingObjectAdd() && !m_canvas.m_dragging_entity &&
                !m_canvas.m_dragging_warp && !m_canvas.m_dragging_door &&
                !m_canvas.m_dragging_tileswap_region) {
                m_canvas.SelectNextObject(ctrl ? -1 : 1);
            }
            break;
        case WXK_SPACE:
            if (m_canvas.m_selected_door_idx >= 0) {
                m_canvas.ToggleSelectedDoorPreview();
            } else {
                m_canvas.ToggleSelectedTileSwapPreview();
            }
            break;
        case 'c':
        case 'C':
            if (ctrl) {
                m_canvas.CopySelectedEntity();
            }
            break;
        case 'v':
        case 'V':
            if (ctrl) {
                m_canvas.PasteEntity();
            }
            break;
        case WXK_INSERT:
            if (shift) {
                m_canvas.AddWarpHalf();
            } else if (ctrl) {
                m_canvas.AddTileSwap();
            } else if (alt) {
                m_canvas.AddDoor();
            } else {
                m_canvas.AddEntity();
            }
            break;
        case WXK_DELETE:
            m_canvas.DeleteSelectedObject();
            break;
        case ',':
        case '<':
            if (m_canvas.m_pending_add_type == GLCanvas::PendingObjectAddType::Door ||
                m_canvas.m_selected_door_idx >= 0) {
                m_canvas.CycleSelectedDoorSize(-1);
            } else if (m_canvas.m_selected_tileswap_region_idx >= 0) {
                m_canvas.CycleSelectedTileSwapShape(-1);
            } else if (m_canvas.m_pending_add_type == GLCanvas::PendingObjectAddType::Warp ||
                       m_canvas.m_selected_warp_idx >= 0) {
                m_canvas.CycleSelectedWarpType(-1);
            } else {
                m_canvas.CycleSelectedEntityId(-1);
            }
            break;
        case '.':
        case '>':
            if (m_canvas.m_pending_add_type == GLCanvas::PendingObjectAddType::Door ||
                m_canvas.m_selected_door_idx >= 0) {
                m_canvas.CycleSelectedDoorSize(1);
            } else if (m_canvas.m_selected_tileswap_region_idx >= 0) {
                m_canvas.CycleSelectedTileSwapShape(1);
            } else if (m_canvas.m_pending_add_type == GLCanvas::PendingObjectAddType::Warp ||
                       m_canvas.m_selected_warp_idx >= 0) {
                m_canvas.CycleSelectedWarpType(1);
            } else {
                m_canvas.CycleSelectedEntityId(1);
            }
            break;
        case '+':
        case '=':
        case WXK_NUMPAD_ADD:
            if (ctrl) {
                int w = 0;
                int h = 0;
                m_canvas.GetClientSize(&w, &h);
                m_canvas.ChangeZoomStep(1, float(w) * 0.5f, float(h) * 0.5f);
            } else {
                m_canvas.m_heightmapRenderer.AdjustZExtent(4.0f);
                m_canvas.RefreshObjectPlacementsFromHeightmap();
            }
            break;
        case '-':
        case WXK_NUMPAD_SUBTRACT:
            if (ctrl) {
                int w = 0;
                int h = 0;
                m_canvas.GetClientSize(&w, &h);
                m_canvas.ChangeZoomStep(-1, float(w) * 0.5f, float(h) * 0.5f);
            } else {
                m_canvas.m_heightmapRenderer.AdjustZExtent(-4.0f);
                m_canvas.RefreshObjectPlacementsFromHeightmap();
            }
            break;
        case 'b':
        case 'B':
            m_canvas.SetBackgroundOpacity(NextOpacityStep(m_canvas.m_bg_opacity));
            m_canvas.NotifyLayerOpacityChanged();
            break;
        case 'g':
        case 'G':
            m_canvas.SetForegroundOpacity(NextOpacityStep(m_canvas.m_fg_opacity));
            m_canvas.NotifyLayerOpacityChanged();
            break;
        case 'e':
        case 'E':
            m_canvas.SetSpriteOpacity(NextOpacityStep(m_canvas.m_sprite_opacity));
            m_canvas.NotifyLayerOpacityChanged();
            break;
        case 'x':
        case 'X':
            if (ctrl) {
                m_canvas.CutSelectedEntity();
            } else {
                m_canvas.m_show_hitboxes = !m_canvas.m_show_hitboxes;
            }
            break;
        case 'w':
        case 'W':
            if (m_canvas.m_selected_tileswap_region_idx >= 0 && shift) {
                ResizeSelectedTileSwapByDelta(0, -1);
            } else if (m_canvas.m_selected_tileswap_region_idx >= 0) {
                m_canvas.NudgeSelectedObject(0.0f, -1.0f, 0.0f);
            } else if (ctrl && (m_canvas.m_selected_entity_idx >= 0 ||
                       m_canvas.m_pending_add_type == GLCanvas::PendingObjectAddType::Entity)) {
                m_canvas.SetSelectedEntityOrientation(Landstalker::Orientation::NW);
            } else if (shift && (m_canvas.m_pending_add_type == GLCanvas::PendingObjectAddType::Warp ||
                                 m_canvas.m_selected_warp_idx >= 0)) {
                m_canvas.ResizeSelectedWarp(0.0f, -1.0f);
            } else if (ctrl && m_canvas.m_selected_warp_idx >= 0) {
                m_canvas.RotateSelectedWarp(0.0f, -1.0f);
            } else {
                m_canvas.NudgeSelectedObject(0.0f, -1.0f, 0.0f);
            }
            break;
        case 'a':
        case 'A':
            if (m_canvas.m_selected_tileswap_region_idx >= 0 && shift) {
                ResizeSelectedTileSwapByDelta(-1, 0);
            } else if (m_canvas.m_selected_tileswap_region_idx >= 0) {
                m_canvas.NudgeSelectedObject(-1.0f, 0.0f, 0.0f);
            } else if (ctrl && (m_canvas.m_selected_entity_idx >= 0 ||
                       m_canvas.m_pending_add_type == GLCanvas::PendingObjectAddType::Entity)) {
                m_canvas.SetSelectedEntityOrientation(Landstalker::Orientation::SW);
            } else if (shift && (m_canvas.m_pending_add_type == GLCanvas::PendingObjectAddType::Warp ||
                                 m_canvas.m_selected_warp_idx >= 0)) {
                m_canvas.ResizeSelectedWarp(-1.0f, 0.0f);
            } else if (ctrl && m_canvas.m_selected_warp_idx >= 0) {
                m_canvas.RotateSelectedWarp(-1.0f, 0.0f);
            } else {
                m_canvas.NudgeSelectedObject(-1.0f, 0.0f, 0.0f);
            }
            break;
        case 's':
        case 'S':
            if (m_canvas.m_selected_tileswap_region_idx >= 0 && shift) {
                ResizeSelectedTileSwapByDelta(0, 1);
            } else if (m_canvas.m_selected_tileswap_region_idx >= 0) {
                m_canvas.NudgeSelectedObject(0.0f, 1.0f, 0.0f);
            } else if (ctrl && (m_canvas.m_selected_entity_idx >= 0 ||
                       m_canvas.m_pending_add_type == GLCanvas::PendingObjectAddType::Entity)) {
                m_canvas.SetSelectedEntityOrientation(Landstalker::Orientation::SE);
            } else if (shift && (m_canvas.m_pending_add_type == GLCanvas::PendingObjectAddType::Warp ||
                                 m_canvas.m_selected_warp_idx >= 0)) {
                m_canvas.ResizeSelectedWarp(0.0f, 1.0f);
            } else if (ctrl && m_canvas.m_selected_warp_idx >= 0) {
                m_canvas.RotateSelectedWarp(0.0f, 1.0f);
            } else {
                m_canvas.NudgeSelectedObject(0.0f, 1.0f, 0.0f);
            }
            break;
        case 'd':
        case 'D':
            if (m_canvas.m_selected_tileswap_region_idx >= 0 && shift) {
                ResizeSelectedTileSwapByDelta(1, 0);
            } else if (m_canvas.m_selected_tileswap_region_idx >= 0) {
                m_canvas.NudgeSelectedObject(1.0f, 0.0f, 0.0f);
            } else if (ctrl && (m_canvas.m_selected_entity_idx >= 0 ||
                       m_canvas.m_pending_add_type == GLCanvas::PendingObjectAddType::Entity)) {
                m_canvas.SetSelectedEntityOrientation(Landstalker::Orientation::NE);
            } else if (shift && (m_canvas.m_pending_add_type == GLCanvas::PendingObjectAddType::Warp ||
                                 m_canvas.m_selected_warp_idx >= 0)) {
                m_canvas.ResizeSelectedWarp(1.0f, 0.0f);
            } else if (ctrl && m_canvas.m_selected_warp_idx >= 0) {
                m_canvas.RotateSelectedWarp(1.0f, 0.0f);
            } else {
                m_canvas.NudgeSelectedObject(1.0f, 0.0f, 0.0f);
            }
            break;
        case 'r':
        case 'R':
            m_canvas.NudgeSelectedObject(0.0f, 0.0f, 0.5f);
            break;
        case 'f':
        case 'F':
            if (ctrl) {
                m_canvas.SetSelectedEntityToFloor();
            } else {
                m_canvas.NudgeSelectedObject(0.0f, 0.0f, -0.5f);
            }
            break;
        case 'h':
        case 'H':
            m_canvas.m_show_heightmap = !m_canvas.m_show_heightmap;
            m_canvas.NotifyLayerOpacityChanged();
            break;
        case 'z':
        case 'Z':
            m_canvas.m_entity_occlusion_idx = (m_canvas.m_entity_occlusion_idx + 1) % 3;
            break;
        case 'p':
        case 'P':
            m_canvas.CycleSelectedEntityPalette();
            break;
    }

    m_canvas.Refresh();
    return true;
}

void GLCanvasRoomMode::HandleMouseMove(const wxMouseEvent& evt)
{
    if (m_canvas.HasPendingObjectAdd()) {
        m_canvas.UpdatePendingObjectAddHover();
        m_canvas.SetCursor(wxCursor(wxCURSOR_CROSS));
        m_canvas.Refresh();
        return;
    }

    if (m_canvas.m_dragging_entity) {
        m_canvas.UpdateEntityDrag(evt);
        return;
    }
    if (m_canvas.m_dragging_warp) {
        m_canvas.UpdateWarpDrag(evt);
        return;
    }
    if (m_canvas.m_dragging_door) {
        m_canvas.UpdateDoorDrag(evt);
        return;
    }
    if (m_canvas.m_dragging_tileswap_region) {
        m_canvas.UpdateTileSwapRegionDrag(evt);
        return;
    }

    if (m_canvas.HitTestRoomInfoLink(evt.GetPosition()) >= 0
        || m_canvas.HitTestRoomActionLink(evt.GetPosition())
        || m_canvas.HitTestRoomShopLink(evt.GetPosition())) {
        m_canvas.SetCursor(wxCursor(wxCURSOR_HAND));
        return;
    }

    int prev_hover_x = m_canvas.m_heightmapRenderer.GetHoverX();
    int prev_hover_y = m_canvas.m_heightmapRenderer.GetHoverY();
    m_canvas.m_heightmapRenderer.SetHoverPoint(
        m_canvas.ScreenToWorldX(evt.GetPosition().x),
        m_canvas.ScreenToWorldY(evt.GetPosition().y));
    if (m_canvas.m_heightmapRenderer.GetHoverX() != prev_hover_x ||
        m_canvas.m_heightmapRenderer.GetHoverY() != prev_hover_y) {
        m_canvas.UpdateStatusBar();
    }

    int hovered_control = m_canvas.HitTestEntityZControl(evt.GetPosition());
    int hovered_body = hovered_control >= 0 ? hovered_control : m_canvas.HitTestEntityBody(evt.GetPosition());
    int hovered_warp_resize = hovered_body < 0 ? m_canvas.HitTestWarpResizeControl(evt.GetPosition()) : 0;
    int hovered_warp = hovered_body < 0 && hovered_warp_resize == 0 ? m_canvas.HitTestWarp(evt.GetPosition()) : -1;
    int hovered = hovered_body >= 0 || hovered_warp >= 0 || hovered_warp_resize != 0 ? hovered_body : m_canvas.HitTestEntity(evt.GetPosition());
    int hovered_tileswap_resize = hovered < 0 && hovered_warp < 0 && hovered_warp_resize == 0
        ? m_canvas.HitTestTileSwapRegionResizeControl(evt.GetPosition())
        : 0;
    int hovered_tileswap_region = hovered < 0 && hovered_warp < 0 && hovered_warp_resize == 0
        && hovered_tileswap_resize == 0
        ? m_canvas.HitTestTileSwapRegion(evt.GetPosition())
        : -1;
    int hovered_door = hovered < 0 && hovered_warp < 0 && hovered_warp_resize == 0
        && hovered_tileswap_resize == 0 && hovered_tileswap_region < 0
        ? m_canvas.HitTestDoor(evt.GetPosition())
        : -1;

    if (hovered != m_canvas.m_hovered_entity_idx || hovered_warp != m_canvas.m_hovered_warp_idx ||
        hovered_tileswap_region != m_canvas.m_hovered_tileswap_region_idx || hovered_door != m_canvas.m_hovered_door_idx) {
        m_canvas.m_hovered_entity_idx = hovered;
        m_canvas.m_hovered_warp_idx = hovered_warp;
        m_canvas.m_hovered_tileswap_region_idx = hovered_tileswap_region;
        m_canvas.m_hovered_door_idx = hovered_door;
    }

    bool z_cursor = hovered_control >= 0 || (m_canvas.m_hovered_entity_idx >= 0 && evt.ControlDown());
    if (z_cursor) {
        m_canvas.SetCursor(wxCursor(wxCURSOR_SIZENS));
    } else if (hovered_warp_resize == 1) {
        m_canvas.SetCursor(wxCursor(wxCURSOR_SIZENWSE));
    } else if (hovered_warp_resize == 2) {
        m_canvas.SetCursor(wxCursor(wxCURSOR_SIZENESW));
    } else if (hovered_tileswap_resize != 0) {
        m_canvas.SetCursor(wxCursor(wxCURSOR_SIZENWSE));
    } else {
        m_canvas.SetCursor(wxCursor((m_canvas.m_hovered_entity_idx >= 0 || m_canvas.m_hovered_warp_idx >= 0 ||
            m_canvas.m_hovered_tileswap_region_idx >= 0 || m_canvas.m_hovered_door_idx >= 0) ? wxCURSOR_HAND : wxCURSOR_ARROW));
    }

    m_canvas.Refresh();
}

void GLCanvasRoomMode::HandleLeftDown(const wxMouseEvent& evt)
{
    GLCanvasObjectCoordinator objects(m_canvas);
    if (m_canvas.HasPendingObjectAdd()) {
        bool pending_entity_add = m_canvas.m_pending_add_type == GLCanvas::PendingObjectAddType::Entity;
        m_canvas.CommitPendingObjectAdd();
        m_canvas.SetFocus();
        if (pending_entity_add && m_canvas.m_selected_entity_idx >= 0) {
            GLCanvasEntityEditor(m_canvas).StartEntityDrag(m_canvas.m_selected_entity_idx, evt, evt.ControlDown());
        }
        m_canvas.Refresh();
        objects.NotifySelectionChanged();
        return;
    }

    if (m_canvas.HitTestRoomActionLink(evt.GetPosition())) {
        wxCommandEvent e(EVT_GPU_OPEN_ROOM_ACTIONS);
        e.SetInt(m_canvas.m_current_room);
        m_canvas.ProcessWindowEvent(e);
        return;
    }

    if (m_canvas.HitTestRoomShopLink(evt.GetPosition())) {
        wxCommandEvent e(EVT_GPU_OPEN_ROOM_SHOP);
        e.SetInt(m_canvas.m_current_room);
        m_canvas.ProcessWindowEvent(e);
        return;
    }

    int room_info_room = m_canvas.HitTestRoomInfoLink(evt.GetPosition());
    if (room_info_room >= 0) {
        m_canvas.NavigateToRoom(static_cast<uint16_t>(room_info_room));
        m_canvas.Refresh();
        objects.NotifySelectionChanged();
        return;
    }

    int control_idx = m_canvas.HitTestEntityZControl(evt.GetPosition());
    m_canvas.m_selected_entity_idx = control_idx >= 0 ? control_idx : m_canvas.HitTestEntityBody(evt.GetPosition());
    if (m_canvas.m_selected_entity_idx >= 0) {
        m_canvas.m_selected_warp_idx = -1;
        m_canvas.m_selected_tileswap_region_idx = -1;
        m_canvas.m_selected_door_idx = -1;
        GLCanvasEntityEditor(m_canvas).StartEntityDrag(
            m_canvas.m_selected_entity_idx,
            evt,
            control_idx >= 0 || evt.ControlDown());
    } else {
        int resize_axis = m_canvas.HitTestWarpResizeControl(evt.GetPosition());
        if (resize_axis != 0 && m_canvas.m_selected_warp_idx >= 0) {
            m_canvas.m_selected_tileswap_region_idx = -1;
            m_canvas.m_selected_door_idx = -1;
            m_canvas.StartWarpResizeDrag(m_canvas.m_selected_warp_idx, resize_axis, evt);
            m_canvas.Refresh();
            objects.NotifySelectionChanged();
            return;
        }

        m_canvas.m_selected_warp_idx = m_canvas.HitTestWarp(evt.GetPosition());
        if (m_canvas.m_selected_warp_idx >= 0) {
            m_canvas.m_selected_tileswap_region_idx = -1;
            m_canvas.m_selected_door_idx = -1;
            m_canvas.StartWarpDrag(m_canvas.m_selected_warp_idx, evt);
        } else {
            m_canvas.m_selected_entity_idx = m_canvas.HitTestEntity(evt.GetPosition());
            if (m_canvas.m_selected_entity_idx >= 0) {
                m_canvas.m_selected_warp_idx = -1;
                m_canvas.m_selected_tileswap_region_idx = -1;
                m_canvas.m_selected_door_idx = -1;
                GLCanvasEntityEditor(m_canvas).StartEntityDrag(
                    m_canvas.m_selected_entity_idx,
                    evt,
                    evt.ControlDown(),
                    true);
            } else {
                int tileswap_resize_axis = m_canvas.HitTestTileSwapRegionResizeControl(evt.GetPosition());
                if (tileswap_resize_axis != 0 && m_canvas.m_selected_tileswap_region_idx >= 0) {
                    m_canvas.m_selected_door_idx = -1;
                    m_canvas.StartTileSwapRegionDrag(m_canvas.m_selected_tileswap_region_idx, tileswap_resize_axis, evt);
                    m_canvas.Refresh();
                    objects.NotifySelectionChanged();
                    return;
                }
                m_canvas.m_selected_tileswap_region_idx = m_canvas.HitTestTileSwapRegion(evt.GetPosition());
                m_canvas.m_hovered_tileswap_region_idx = m_canvas.m_selected_tileswap_region_idx;
                if (m_canvas.m_selected_tileswap_region_idx >= 0) {
                    m_canvas.m_selected_door_idx = -1;
                    m_canvas.StartTileSwapRegionDrag(m_canvas.m_selected_tileswap_region_idx, 0, evt);
                } else {
                    m_canvas.m_selected_door_idx = m_canvas.HitTestDoor(evt.GetPosition());
                    m_canvas.m_hovered_door_idx = m_canvas.m_selected_door_idx;
                    if (m_canvas.m_selected_door_idx >= 0) {
                        m_canvas.StartDoorDrag(m_canvas.m_selected_door_idx, evt);
                    } else {
                        m_canvas.m_dragging_pan = true;
                        m_canvas.m_drag_pan_start_mouse = evt.GetPosition();
                        m_canvas.m_drag_pan_start_cam_x = m_canvas.m_cam_x;
                        m_canvas.m_drag_pan_start_cam_y = m_canvas.m_cam_y;
                        m_canvas.SetCursor(wxCursor(wxCURSOR_SIZING));
                        if (!m_canvas.HasCapture()) {
                            m_canvas.CaptureMouse();
                        }
                    }
                }
            }
        }
    }
    m_canvas.Refresh();
    objects.NotifySelectionChanged();
}

bool GLCanvasRoomMode::HandleLeftDClick(const wxMouseEvent& evt)
{
    GLCanvasObjectCoordinator objects(m_canvas);
    if (!objects.SelectAt(evt.GetPosition())) {
        return false;
    }

    CancelActiveDrag();
    objects.NotifySelectionChanged();
    objects.OpenSelectedProperties();
    m_canvas.UpdateStatusBar();
    m_canvas.Refresh();
    return true;
}

void GLCanvasRoomMode::HandleLeftUp(const wxMouseEvent& /*evt*/)
{
    if (m_canvas.m_dragging_entity) {
        m_canvas.EndEntityDrag();
    } else if (m_canvas.m_dragging_warp) {
        m_canvas.EndWarpDrag();
    } else if (m_canvas.m_dragging_door) {
        m_canvas.EndDoorDrag();
    } else if (m_canvas.m_dragging_tileswap_region) {
        m_canvas.EndTileSwapRegionDrag();
    } else if (m_canvas.m_dragging_pan) {
        m_canvas.m_dragging_pan = false;
        if (m_canvas.HasCapture()) {
            m_canvas.ReleaseMouse();
        }
        m_canvas.SetCursor(wxCursor(wxCURSOR_ARROW));
    }
}

void GLCanvasRoomMode::HandleRightDown(const wxMouseEvent& evt)
{
    GLCanvasObjectCoordinator objects(m_canvas);
    if (m_canvas.HasPendingObjectAdd()) {
        m_canvas.CancelPendingObjectAdd();
        objects.NotifySelectionChanged();
        return;
    }

    if (m_canvas.HitTestRoomActionLink(evt.GetPosition())) {
        wxCommandEvent e(EVT_GPU_OPEN_ROOM_ACTIONS);
        e.SetInt(m_canvas.m_current_room);
        m_canvas.ProcessWindowEvent(e);
        return;
    }

    if (m_canvas.HitTestRoomShopLink(evt.GetPosition())) {
        wxCommandEvent e(EVT_GPU_OPEN_ROOM_SHOP);
        e.SetInt(m_canvas.m_current_room);
        m_canvas.ProcessWindowEvent(e);
        return;
    }

    int room_info_room = m_canvas.HitTestRoomInfoLink(evt.GetPosition());
    if (room_info_room >= 0) {
        m_canvas.NavigateToRoom(static_cast<uint16_t>(room_info_room));
        m_canvas.Refresh();
        objects.NotifySelectionChanged();
        return;
    }

    int warp_idx = m_canvas.HitTestWarp(evt.GetPosition());
    if (warp_idx >= 0) {
        m_canvas.m_selected_warp_idx = warp_idx;
        m_canvas.m_selected_entity_idx = -1;
        m_canvas.m_selected_tileswap_region_idx = -1;
        m_canvas.m_selected_door_idx = -1;
        m_canvas.NavigateToRoom(m_canvas.m_warps[static_cast<std::size_t>(warp_idx)].DestinationRoom());
        m_canvas.Refresh();
        objects.NotifySelectionChanged();
        return;
    }

    m_canvas.m_selected_entity_idx = m_canvas.HitTestEntityBody(evt.GetPosition());
    if (m_canvas.m_selected_entity_idx < 0) {
        m_canvas.m_selected_entity_idx = m_canvas.HitTestEntity(evt.GetPosition());
    }
    if (m_canvas.m_selected_entity_idx >= 0) {
        m_canvas.m_selected_warp_idx = -1;
        m_canvas.m_selected_tileswap_region_idx = -1;
        m_canvas.m_selected_door_idx = -1;
        GLCanvasEntityEditor(m_canvas).StartEntityDrag(m_canvas.m_selected_entity_idx, evt, true);
    } else {
        int tileswap_region = m_canvas.HitTestTileSwapRegion(evt.GetPosition());
        if (tileswap_region >= 0) {
            m_canvas.m_selected_entity_idx = -1;
            m_canvas.m_selected_warp_idx = -1;
            m_canvas.m_selected_tileswap_region_idx = tileswap_region;
            m_canvas.m_selected_door_idx = -1;
            m_canvas.m_hovered_tileswap_region_idx = tileswap_region;
            m_canvas.ToggleSelectedTileSwapPreview();
        } else {
            int door_idx = m_canvas.HitTestDoor(evt.GetPosition());
            if (door_idx >= 0) {
                m_canvas.m_selected_entity_idx = -1;
                m_canvas.m_selected_warp_idx = -1;
                m_canvas.m_selected_tileswap_region_idx = -1;
                m_canvas.m_selected_door_idx = door_idx;
                m_canvas.m_hovered_door_idx = door_idx;
                m_canvas.ToggleSelectedDoorPreview();
            }
        }
    }
    m_canvas.Refresh();
    objects.NotifySelectionChanged();
}

void GLCanvasRoomMode::HandleRightUp(const wxMouseEvent& /*evt*/)
{
    if (m_canvas.m_dragging_entity) {
        m_canvas.EndEntityDrag();
    }
}

void GLCanvasRoomMode::HandleMouseLeave(const wxMouseEvent& /*evt*/)
{
    if (m_canvas.m_dragging_entity || m_canvas.m_dragging_warp ||
        m_canvas.m_dragging_door || m_canvas.m_dragging_tileswap_region ||
        m_canvas.m_dragging_pan) {
        return;
    }
    m_canvas.m_hovered_entity_idx = -1;
    m_canvas.m_hovered_warp_idx = -1;
    m_canvas.m_hovered_tileswap_region_idx = -1;
    m_canvas.m_hovered_door_idx = -1;
    m_canvas.m_heightmapRenderer.ClearHover();
    m_canvas.SetCursor(wxCursor(wxCURSOR_ARROW));
    m_canvas.UpdateStatusBar();
    m_canvas.Refresh();
}

void GLCanvasRoomMode::CancelActiveDrag()
{
    m_canvas.m_dragging_entity = false;
    m_canvas.m_dragging_warp = false;
    m_canvas.m_dragging_door = false;
    m_canvas.m_dragging_tileswap_region = false;
    m_canvas.m_dragging_pan = false;
    if (m_canvas.HasCapture()) {
        m_canvas.ReleaseMouse();
    }
    m_canvas.SetCursor(wxCursor(wxCURSOR_ARROW));
}

void GLCanvasRoomMode::ResizeSelectedTileSwapByDelta(int dw, int dh)
{
    if (m_canvas.m_selected_tileswap_region_idx < 0) {
        return;
    }
    m_canvas.CaptureObjectUndoState();
    GLCanvasTileSwapEditor(m_canvas).ResizeSelectedTileSwapByDelta(dw, dh);
    GLCanvasObjectCoordinator(m_canvas).NotifyRoomDataChanged(false, false, true, false);
}

void GLCanvasRoomMode::UpdateAnimations(float dt)
{
    // Recompute floors/projections periodically instead of every paint.
    // This avoids heavy per-frame work, which is especially noticeable at high zoom.
    if ((m_canvas.m_animation_update_count & 0x07) == 0) {
        GLCanvasObjectCoordinator(m_canvas).RefreshPlacementsFromHeightmap();
    }

    auto sprite_data = m_canvas.m_gd->GetSpriteData();
    for (auto& inst : m_canvas.m_instances) {
        if (!sprite_data->IsEntity(inst.entity_id)) {
            continue;
        }
        uint8_t sprite_id = sprite_data->GetSpriteFromEntity(inst.entity_id);
        auto flags = sprite_data->GetSpriteAnimationFlags(sprite_id);
        auto animations = sprite_data->GetSpriteAnimations(sprite_id);
        if (animations.empty()) {
            continue;
        }
        bool has_away = !flags.do_not_rotate && !sprite_data->IsEntityItem(inst.entity_id);
        int towards = 0;
        int away = 0;
        if (flags.has_full_animations) {
            towards = 1;
            away = 1;
        }
        if (has_away) {
            towards = towards * 2 + 1;
            away = away * 2;
        }
        int animation_id = inst.dy < 0 ? away : towards;
        if (animation_id >= static_cast<int>(animations.size())) {
            animation_id = 0;
        }
        const auto& frames = sprite_data->GetSpriteAnimationFrames(animations[animation_id]);
        if (!frames.empty() && !sprite_data->IsEntityItem(inst.entity_id)) {
            inst.anim_timer += inst.anim_speed * 8.0f * dt;
            while (inst.anim_timer >= frames.size()) {
                inst.anim_timer -= frames.size();
            }
        }
    }

    ++m_canvas.m_animation_update_count;
}

void GLCanvasRoomMode::Render(int width, int height)
{
    uint32_t selected_entity_id = 0;
    uint32_t hovered_entity_id = 0;
    if (m_canvas.m_selected_entity_idx >= 0 &&
        m_canvas.m_selected_entity_idx < static_cast<int>(m_canvas.m_instances.size())) {
        selected_entity_id = m_canvas.m_instances[static_cast<std::size_t>(m_canvas.m_selected_entity_idx)].instance_id;
    }
    if (m_canvas.m_hovered_entity_idx >= 0 &&
        m_canvas.m_hovered_entity_idx < static_cast<int>(m_canvas.m_instances.size())) {
        hovered_entity_id = m_canvas.m_instances[static_cast<std::size_t>(m_canvas.m_hovered_entity_idx)].instance_id;
    }
    GLCanvasObjectSupport::SortEntitiesGeometrically(m_canvas.m_instances);
    m_canvas.m_selected_entity_idx = selected_entity_id != 0
        ? m_canvas.FindInstanceIndex(selected_entity_id)
        : -1;
    m_canvas.m_hovered_entity_idx = hovered_entity_id != 0
        ? m_canvas.FindInstanceIndex(hovered_entity_id)
        : -1;

    // Delegate drawing in strict layer order to keep occlusion deterministic.
    // Earlier passes also prepare stencil information used by later passes.
    m_canvas.m_mapRenderer.Render();
    if (m_canvas.m_show_heightmap) {
        m_canvas.m_heightmapRenderer.Render(m_canvas.m_heightmap_opacity);
    }
    if (m_canvas.m_show_tile_swaps) {
        m_canvas.RenderTileSwapOutlines();
        m_canvas.RenderDoors();
    }
    if (m_canvas.m_show_warps) {
        m_canvas.RenderWarps();
    }
    if (m_canvas.HasPendingObjectAdd()) {
        GLCanvasWarpEditor(m_canvas).RenderPendingWarpGhost();
        GLCanvasDoorEditor(m_canvas).RenderPendingDoorGhost();
    }

    SpriteRenderer::OcclusionMode occlusion_mode = SpriteRenderer::OcclusionMode::AlwaysOnTop;
    switch (m_canvas.m_entity_occlusion_idx) {
        case 1:
            occlusion_mode = SpriteRenderer::OcclusionMode::ObscuredTransparent;
            break;
        case 2:
            occlusion_mode = SpriteRenderer::OcclusionMode::ObscuredHidden;
            break;
        case 0:
        default:
            occlusion_mode = SpriteRenderer::OcclusionMode::AlwaysOnTop;
            break;
    }

    const GLint sprite_occlusion_ref = m_canvas.m_show_heightmap ? 0x01 : 0x05;
    const GLint sprite_occlusion_mask = m_canvas.m_show_heightmap ? 0x01 : 0x05;
    auto build_entity_occlusion_stencil = [this](
        GLint entity_back_depth,
        GLint entity_front_depth,
        float entity_z,
        float entity_min_x,
        float entity_min_y,
        float entity_max_x,
        float entity_max_y,
        float sprite_min_x,
        float sprite_min_y,
        float sprite_max_x,
        float sprite_max_y) {
        m_canvas.m_heightmapRenderer.BuildEntityOcclusionStencil(
            entity_back_depth,
            entity_front_depth,
            entity_z,
            entity_min_x,
            entity_min_y,
            entity_max_x,
            entity_max_y,
            sprite_min_x,
            sprite_min_y,
            sprite_max_x,
            sprite_max_y);
        if (!m_canvas.m_show_heightmap) {
            m_canvas.m_mapRenderer.BuildForegroundCoverageStencil();
        }
    };
    auto floor_at_point = [this](float x, float y) {
        return m_canvas.FloorUnderPoint(x, y);
    };
    auto shadow_occluded = [this](float min_x, float min_y, float max_x, float max_y, float z) {
        return m_canvas.ShadowOccludedByHeightmap(min_x, min_y, max_x, max_y, z);
    };
    auto build_shadow_occlusion_stencil = [this](float min_x, float min_y, float max_x, float max_y, float z, float screen_min_x, float screen_min_y, float screen_max_x, float screen_max_y) {
        GLint back_depth = std::clamp(static_cast<int>(std::floor(min_x + min_y + 1.0f)), 0, 255);
        GLint front_depth = std::clamp(static_cast<int>(std::ceil(max_x + max_y + 25.0f)), 0, 255);
        m_canvas.m_heightmapRenderer.BuildEntityOcclusionStencil(
            back_depth,
            front_depth,
            z,
            min_x,
            min_y,
            max_x,
            max_y,
            screen_min_x,
            screen_min_y,
            screen_max_x,
            screen_max_y);
    };

    bool pending_entity_preview = m_canvas.m_pending_add_type == GLCanvas::PendingObjectAddType::Entity;
    if (m_canvas.m_show_entities || m_canvas.m_show_hitboxes || pending_entity_preview) {
        std::set<uint32_t> collided_entities = FindCollidedEntities(m_canvas.m_instances);
        int selected_collision_warning = 0;
        if (m_canvas.m_selected_entity_idx >= 0 &&
            m_canvas.m_selected_entity_idx < static_cast<int>(m_canvas.m_instances.size())) {
            const SpriteInstance& selected = m_canvas.m_instances[static_cast<std::size_t>(m_canvas.m_selected_entity_idx)];
            if (m_canvas.EntityCollidesWithHeightmap(selected)) {
                selected_collision_warning = 2;
            } else if (collided_entities.count(selected.instance_id) != 0) {
                selected_collision_warning = 1;
            }
        }

        if (m_canvas.m_show_entities || m_canvas.m_show_hitboxes) {
            m_canvas.m_spriteRenderer.Render(
                m_canvas.m_instances,
                m_canvas.m_selected_entity_idx,
                selected_collision_warning,
                occlusion_mode,
                m_canvas.m_show_entities,
                m_canvas.m_show_hitboxes,
                sprite_occlusion_ref,
                sprite_occlusion_mask,
                build_entity_occlusion_stencil,
                floor_at_point,
                shadow_occluded,
                build_shadow_occlusion_stencil,
                [&collided_entities](uint32_t instance_id) {
                    return collided_entities.count(instance_id) != 0;
                });

            m_canvas.RenderEntityControls();
            m_canvas.RenderSelectedEntityTooltip();
        }

        SpriteInstance ghost{};
        if (m_canvas.BuildPendingEntityPreviewInstance(ghost)) {
            // Restore the world-space ModelView matrix, which may have been reset to
            // identity by RenderSelectedEntityTooltip (or RenderEntityControls) for HUD drawing.
            glMatrixMode(GL_MODELVIEW);
            glLoadIdentity();
            glTranslatef(m_canvas.m_cam_x, m_canvas.m_cam_y, 0.0f);
            glScalef(m_canvas.ZoomFactor(), m_canvas.ZoomFactor(), 1.0f);

            std::vector<SpriteInstance> ghost_instances{ghost};
            m_canvas.m_spriteRenderer.SetOpacity(0.45f);
            m_canvas.m_spriteRenderer.Render(
                ghost_instances,
                -1,
                0,
                occlusion_mode,
                true,
                m_canvas.m_show_hitboxes,
                sprite_occlusion_ref,
                sprite_occlusion_mask,
                build_entity_occlusion_stencil,
                floor_at_point,
                shadow_occluded,
                build_shadow_occlusion_stencil,
                [](uint32_t) {
                    return false;
                });
            m_canvas.m_spriteRenderer.SetOpacity(m_canvas.m_sprite_opacity);
        }
    }
    if (m_canvas.m_show_warps) {
        m_canvas.RenderSelectedWarpTooltip();
    }
    if (m_canvas.m_show_tile_swaps) {
        m_canvas.RenderSelectedDoorTooltip();
        m_canvas.RenderSelectedTileSwapRegionTooltip();
    }
    m_canvas.RenderPendingObjectAddOverlay();

    m_canvas.RenderRoomInfoTable(width, height);
    m_canvas.SwapBuffers();
    m_canvas.RecordRenderedFrame();
}
