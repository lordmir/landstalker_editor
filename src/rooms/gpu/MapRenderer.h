#ifndef _MAP_RENDERER_H_
#define _MAP_RENDERER_H_

#include <vector>
#include <memory>
#include <string>
#include <chrono>
#include <landstalker/main/GameData.h>
#include <landstalker/3d_maps/Tilemap3D.h>
#include <rooms/gpu/GLLoader.h>

class MapRenderer {
public:
    MapRenderer(std::shared_ptr<Landstalker::GameData> gd);

    void Init();
    void LoadRoom(uint16_t roomnum);
    void LoadPreviewRoom(uint16_t roomnum, std::shared_ptr<const Landstalker::Tilemap3D> map);
    void InvalidateBlock(int x, int y, Landstalker::Tilemap3D::Layer layer);
    void FlushBlockChanges();
    bool HasAnimatedTiles() const { return m_has_animated_tiles; }
    void Render();
    void RenderBackgroundOnly();
    void RenderBackgroundWithOpacity(float alpha);
    void RenderForegroundOnly();
    void RenderForegroundWithOpacity(float alpha);
    void RenderPriorityHighlight(Landstalker::Tilemap3D::Layer layer, float r, float g, float b, float alpha);
    struct BlockPreview { int x, y; uint16_t block; };
    void RenderBlockPreviews(const std::vector<BlockPreview>& cells, Landstalker::Tilemap3D::Layer layer,
                             float opacity, bool highlight);
    void BuildForegroundCoverageStencil();
    void SetBackgroundOpacity(float opacity) { m_bg_opacity = opacity; }
    void SetForegroundOpacity(float opacity) { m_fg_opacity = opacity; }

    int GetRoomWidth() const { return m_room_w; }
    int GetRoomHeight() const { return m_room_h; }
    void SetRoomOrigin(int left, int top) { m_room_left = left; m_room_top = top; }
    int GetRoomLeft() const { return m_room_left; }
    int GetRoomTop() const { return m_room_top; }

private:
    void UploadRoomMap(uint16_t roomnum, const Landstalker::Tilemap3D& map);
    void InitShaders();
    // Activates the map shader with all textures bound and default uniforms
    // (no priority filter/highlight) and blending enabled. Callers override
    // u_alpha and the priority uniforms as needed.
    void BindMapShaderState(GLuint map_tex_id, float map_w, float map_h);
    // Emits one textured quad per room block, offset horizontally by x_offset.
    void DrawRoomQuads(float x_offset) const;
    int m_tile_count = 0;
    int m_block_count = 0;

    std::shared_ptr<Landstalker::GameData> m_gd;
    GLuint m_map_shader_program;
    struct DirtyRegion {
        int left = 0, top = 0, right = -1, bottom = -1;
    };
    DirtyRegion m_bg_changes, m_fg_changes;
    std::shared_ptr<const Landstalker::Tilemap3D> m_pending_map;
    bool m_has_animated_tiles = false;
    GLuint m_map_tex_id;
    GLuint m_fg_map_tex_id;
    GLuint m_blockset_tex_id;
    GLuint m_tileset_tex_id;
    GLuint m_room_pal_tex_id;
    GLuint m_anim_meta_tex_id;
    GLuint m_anim_meta2_tex_id;
    GLuint m_editor_preview_map_tex_id;
    int m_tileset_tex_rows;
    std::chrono::steady_clock::time_point m_start_time;

    int m_room_w, m_room_h, m_room_left, m_room_top;
    uint16_t m_current_room;
    float m_bg_opacity;
    float m_fg_opacity;
};

#endif // _MAP_RENDERER_H_
