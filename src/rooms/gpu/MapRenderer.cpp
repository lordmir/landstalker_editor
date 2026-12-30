#include <rooms/gpu/MapRenderer.h>
#include <rooms/RoomRenderAssets.h>
#include <rooms/gpu/GLLoader.h>
#include <rooms/gpu/ShaderSources.h>
#include <landstalker/main/GameData.h>
#include <algorithm>
#include <chrono>

using namespace Landstalker;

MapRenderer::MapRenderer(std::shared_ptr<GameData> gd)
    : m_gd(gd), m_map_shader_program(0), m_map_tex_id(0), m_fg_map_tex_id(0),
      m_blockset_tex_id(0), m_tileset_tex_id(0), m_room_pal_tex_id(0),
    m_anim_meta_tex_id(0), m_anim_meta2_tex_id(0), m_editor_preview_map_tex_id(0), m_tileset_tex_rows(0),
      m_start_time(std::chrono::steady_clock::now()),
      m_room_w(0), m_room_h(0), m_room_left(0), m_room_top(0), m_current_room(0),
      m_bg_opacity(1.0f), m_fg_opacity(1.0f)
{
}

void MapRenderer::Init() {
    InitShaders();
}

void MapRenderer::LoadRoom(uint16_t roomnum) {
    auto rd = m_gd ? m_gd->GetRoomData() : nullptr;
    if (!rd || roomnum >= rd->GetRoomCount()) return;
    auto entry = rd->GetMapForRoom(roomnum);
    LoadPreviewRoom(roomnum, entry ? entry->GetData() : nullptr);
}

void MapRenderer::LoadPreviewRoom(uint16_t roomnum, std::shared_ptr<const Tilemap3D> map) {
    // Picking and centering need the new bounds immediately. Texture updates
    // wait until paint, when this canvas has made its GL context current.
    m_current_room = roomnum;
    m_room_w = map ? map->GetWidth() : 0;
    m_room_h = map ? map->GetHeight() : 0;
    m_room_left = map ? map->GetLeft() : 0;
    m_room_top = map ? map->GetTop() : 0;
    m_pending_map = std::move(map);
    m_block_count = 0;
    m_bg_changes = {};
    m_fg_changes = {};
    m_has_animated_tiles = false;
}

void MapRenderer::InvalidateBlock(int x, int y, Tilemap3D::Layer layer) {
    if (x < 0 || y < 0 || x >= m_room_w || y >= m_room_h) return;
    auto& area = layer == Tilemap3D::Layer::FG ? m_fg_changes : m_bg_changes;
    if (area.right < 0) {
        area = {x, y, x, y};
    } else {
        area.left = std::min(area.left, x);
        area.top = std::min(area.top, y);
        area.right = std::max(area.right, x);
        area.bottom = std::max(area.bottom, y);
    }
}

// Run once per paint with the canvas context current, including after a mode switch.
void MapRenderer::FlushBlockChanges() {
    if (m_pending_map) {
        auto map = std::move(m_pending_map);
        UploadRoomMap(m_current_room, *map);
        return;
    }
    if (!m_block_count || (m_bg_changes.right < 0 && m_fg_changes.right < 0)) return;
    auto rooms = m_gd ? m_gd->GetRoomData() : nullptr;
    if (!rooms || m_current_room >= rooms->GetRoomCount()) return;
    auto entry = rooms->GetMapForRoom(m_current_room);
    auto map = entry ? entry->GetData() : nullptr;
    if (!map || map->GetWidth() != m_room_w || map->GetHeight() != m_room_h) return;

    auto upload = [&](DirtyRegion& area, GLuint texture, Tilemap3D::Layer layer) {
        if (area.right < 0 || !texture) return;
        const int width = area.right - area.left + 1;
        const int height = area.bottom - area.top + 1;
        std::vector<uint8_t> pixels(width * height * 4, 0);
        size_t offset = 0;
        for (int y = area.top; y <= area.bottom; ++y) {
            for (int x = area.left; x <= area.right; ++x) {
                const auto block = map->GetBlock(static_cast<uint16_t>(y * m_room_w + x), layer).value;
                pixels[offset] = block & 0xff;
                pixels[offset + 1] = block >> 8;
                offset += 4;
            }
        }
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexSubImage2D(GL_TEXTURE_2D, 0, area.left, area.top, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        area = {};
    };
    upload(m_bg_changes, m_map_tex_id, Tilemap3D::Layer::BG);
    upload(m_fg_changes, m_fg_map_tex_id, Tilemap3D::Layer::FG);
}

void MapRenderer::UploadRoomMap(uint16_t roomnum, const Tilemap3D& map) {
    auto rd = m_gd ? m_gd->GetRoomData() : nullptr;
    if (!rd || roomnum >= rd->GetRoomCount()) return;
    auto room = rd->GetRoom(roomnum);
    if (!room) return;
    RoomRenderAssets assets(*rd, *room);
    auto blockset = assets.CombinedBlocks();
    if (!blockset) return;
    auto tileset_entry = assets.tileset;
    auto tileset = tileset_entry->GetData();
    auto pal = assets.palette->GetData();

    m_tile_count = static_cast<int>(tileset->GetTileCount());
    m_block_count = static_cast<int>(blockset->size());
    m_bg_changes = {};
    m_fg_changes = {};
    m_has_animated_tiles = false;
    m_current_room = roomnum;
    m_room_w = map.GetWidth(); m_room_h = map.GetHeight();
    m_room_left = map.GetLeft(); m_room_top = map.GetTop();
    std::vector<uint8_t> map_rgba(m_room_w * m_room_h * 4, 0);
    for(size_t i=0; i<static_cast<size_t>(m_room_w * m_room_h); ++i) {
        uint16_t block = map.GetBlock(static_cast<uint16_t>(i), Tilemap3D::Layer::BG).value;
        map_rgba[i*4 + 0] = block & 0xFF;
        map_rgba[i*4 + 1] = (block >> 8) & 0xFF;
    }
    if (m_map_tex_id) glDeleteTextures(1, &m_map_tex_id);
    glGenTextures(1, &m_map_tex_id); glBindTexture(GL_TEXTURE_2D, m_map_tex_id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, m_room_w, m_room_h, 0, GL_RGBA, GL_UNSIGNED_BYTE, map_rgba.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    std::vector<uint8_t> fg_map_rgba(m_room_w * m_room_h * 4, 0);
    for(size_t i=0; i<static_cast<size_t>(m_room_w * m_room_h); ++i) {
        uint16_t block = map.GetBlock(static_cast<uint16_t>(i), Tilemap3D::Layer::FG).value;
        fg_map_rgba[i*4 + 0] = block & 0xFF;
        fg_map_rgba[i*4 + 1] = (block >> 8) & 0xFF;
    }
    if (m_fg_map_tex_id) glDeleteTextures(1, &m_fg_map_tex_id);
    glGenTextures(1, &m_fg_map_tex_id); glBindTexture(GL_TEXTURE_2D, m_fg_map_tex_id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, m_room_w, m_room_h, 0, GL_RGBA, GL_UNSIGNED_BYTE, fg_map_rgba.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    std::vector<uint8_t> bs_data(2 * blockset->size() * 2 * 4, 0);
    for(int i=0; i<blockset->size(); ++i) {
        for(int ty=0; ty<2; ++ty) for(int tx=0; tx<2; ++tx) {
            uint16_t val = blockset->at(i).GetTile(tx, ty).GetTileValue();
            int base = (i * 2 + ty) * 2 * 4 + tx * 4;
            bs_data[base + 0] = val & 0xFF; bs_data[base + 1] = (val >> 8) & 0xFF;
        }
    }
    if (m_blockset_tex_id) glDeleteTextures(1, &m_blockset_tex_id);
    glGenTextures(1, &m_blockset_tex_id); glBindTexture(GL_TEXTURE_2D, m_blockset_tex_id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 2, static_cast<GLsizei>(blockset->size() * 2), 0, GL_RGBA, GL_UNSIGNED_BYTE, bs_data.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    std::vector<uint8_t> ts_data;
    size_t base_tile_count = tileset->GetTileCount();
    ts_data.reserve(base_tile_count * 64);
    for(size_t i=0; i < base_tile_count; ++i) {
        auto pix = tileset->GetTile(Tile(static_cast<uint16_t>(i))); ts_data.insert(ts_data.end(), pix.begin(), pix.end());
    }

    // Build per-tile animation metadata and append animated frames after the base tileset.
    const auto& anim_entries = rd->GetAnimatedTilesets(tileset_entry->GetName());
    std::vector<uint8_t> anim_meta_1(base_tile_count * 4, 0);
    std::vector<uint8_t> anim_meta_2(base_tile_count * 4, 0);
    size_t appended_tile_count = 0;
    for (const auto& anim_entry : anim_entries) {
        auto anim = anim_entry ? anim_entry->GetData() : nullptr;
        if (!anim) continue;
        size_t start_tile = anim->GetStartTile().GetIndex();
        size_t frame_tiles = anim->GetFrameSizeTiles();
        size_t frame_count = anim->GetAnimationFrames();
        size_t speed = anim->GetAnimationSpeed();
        if (frame_count == 0 || frame_tiles == 0) continue;

        if (frame_count > 1 && start_tile < base_tile_count) m_has_animated_tiles = true;
        size_t anim_start_index = base_tile_count + appended_tile_count;
        for (size_t f = 0; f < frame_count; ++f) {
            for (size_t t = 0; t < frame_tiles; ++t) {
                size_t tile_index = start_tile + t;
                auto pix = anim->GetTile(Tile(static_cast<uint16_t>(tile_index)), static_cast<uint8_t>(f));
                ts_data.insert(ts_data.end(), pix.begin(), pix.end());
            }
        }

        for (size_t t = 0; t < frame_tiles; ++t) {
            size_t tile_index = start_tile + t;
            if (tile_index >= base_tile_count) continue;
            size_t meta_idx = tile_index * 4;
            size_t frame_offset = anim_start_index + t;
            anim_meta_1[meta_idx + 0] = static_cast<uint8_t>(frame_count);
            anim_meta_1[meta_idx + 1] = static_cast<uint8_t>(speed);
            anim_meta_1[meta_idx + 2] = static_cast<uint8_t>(frame_tiles);
            anim_meta_1[meta_idx + 3] = static_cast<uint8_t>(frame_offset & 0xFF);
            anim_meta_2[meta_idx + 0] = static_cast<uint8_t>((frame_offset >> 8) & 0xFF);
        }

        appended_tile_count += frame_count * frame_tiles;
    }

    if (base_tile_count > 0) {
        if (m_anim_meta_tex_id) glDeleteTextures(1, &m_anim_meta_tex_id);
        glGenTextures(1, &m_anim_meta_tex_id); glBindTexture(GL_TEXTURE_2D, m_anim_meta_tex_id);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, (int)base_tile_count, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, anim_meta_1.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        if (m_anim_meta2_tex_id) glDeleteTextures(1, &m_anim_meta2_tex_id);
        glGenTextures(1, &m_anim_meta2_tex_id); glBindTexture(GL_TEXTURE_2D, m_anim_meta2_tex_id);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, (int)base_tile_count, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, anim_meta_2.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }

    if (m_tileset_tex_id) glDeleteTextures(1, &m_tileset_tex_id);
    glGenTextures(1, &m_tileset_tex_id); glBindTexture(GL_TEXTURE_2D, m_tileset_tex_id);
    m_tileset_tex_rows = static_cast<int>(ts_data.size() / 8);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, 8, m_tileset_tex_rows, 0, GL_LUMINANCE, GL_UNSIGNED_BYTE, ts_data.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    std::vector<uint8_t> rpal_data(16 * 4, 0);
    for(uint8_t i=0; i<16; ++i) {
        uint32_t c = pal->getRGBA(i);
        rpal_data[i*4 + 0] = (c >> 16) & 0xFF; rpal_data[i*4 + 1] = (c >> 8) & 0xFF;
        rpal_data[i*4 + 2] = (c >> 0) & 0xFF; rpal_data[i*4 + 3] = (c >> 24) & 0xFF;
    }
    if (m_room_pal_tex_id) glDeleteTextures(1, &m_room_pal_tex_id);
    glGenTextures(1, &m_room_pal_tex_id); glBindTexture(GL_TEXTURE_2D, m_room_pal_tex_id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 16, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, rpal_data.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

void MapRenderer::BindMapShaderState(GLuint map_tex_id, float map_w, float map_h) {
    glUseProgram(m_map_shader_program);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, map_tex_id); glUniform1i(glGetUniformLocation(m_map_shader_program, "u_map"), 0);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, m_blockset_tex_id); glUniform1i(glGetUniformLocation(m_map_shader_program, "u_blockset"), 1);
    glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, m_tileset_tex_id); glUniform1i(glGetUniformLocation(m_map_shader_program, "u_tileset"), 2);
    glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, m_room_pal_tex_id); glUniform1i(glGetUniformLocation(m_map_shader_program, "u_palette"), 3);
    glActiveTexture(GL_TEXTURE4); glBindTexture(GL_TEXTURE_2D, m_anim_meta_tex_id); glUniform1i(glGetUniformLocation(m_map_shader_program, "u_anim_metadata1"), 4);
    glActiveTexture(GL_TEXTURE5); glBindTexture(GL_TEXTURE_2D, m_anim_meta2_tex_id); glUniform1i(glGetUniformLocation(m_map_shader_program, "u_anim_metadata2"), 5);
    glUniform2f(glGetUniformLocation(m_map_shader_program, "u_map_size"), map_w, map_h);
    glUniform1i(glGetUniformLocation(m_map_shader_program, "u_tileset_height"), m_tileset_tex_rows);
    glUniform1i(glGetUniformLocation(m_map_shader_program, "u_require_priority"), 0);
    glUniform1i(glGetUniformLocation(m_map_shader_program, "u_highlight_priority"), 0);
    {
        auto now = std::chrono::steady_clock::now();
        std::chrono::duration<float> dt = now - m_start_time;
        glUniform1f(glGetUniformLocation(m_map_shader_program, "u_time"), dt.count());
    }
    glUniform1i(glGetUniformLocation(m_map_shader_program, "u_num_tiles"), m_tile_count);
    glUniform1i(glGetUniformLocation(m_map_shader_program, "u_num_blocks"), m_block_count);
    glUniform1f(glGetUniformLocation(m_map_shader_program, "u_alpha"), 1.0f);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void MapRenderer::DrawRoomQuads(float x_offset) const {
    // Every block in the room grid is drawn as a 32x32 square quad. Map moves
    // of one block translate to (32, 16) / (-32, 16) pixels, so the quads
    // overlap; the fragment shader maps them into isometric diamond shapes
    // using the map coordinates passed as texture coordinates.
    glBegin(GL_QUADS);
    for (int y = 0; y < m_room_h; ++y) {
        for (int x = 0; x < m_room_w; ++x) {
            float px = 32.0f * x - 32.0f * y + 512.0f + x_offset;
            float py = 16.0f * x + 16.0f * y + 100.0f;
            glTexCoord2f((float)x, (float)y); glVertex2f(px, py);
            glTexCoord2f((float)x + 1.0f, (float)y); glVertex2f(px + 32.0f, py);
            glTexCoord2f((float)x + 1.0f, (float)y + 1.0f); glVertex2f(px + 32.0f, py + 32.0f);
            glTexCoord2f((float)x, (float)y + 1.0f); glVertex2f(px, py + 32.0f);
        }
    }
    glEnd();
}

void MapRenderer::Render() {
    if (m_bg_opacity <= 0.0f && m_fg_opacity <= 0.0f) {
        return;
    }
    if (!m_block_count || !m_map_tex_id || !m_map_shader_program) {
        return;
    }

    BindMapShaderState(m_map_tex_id, (float)m_room_w, (float)m_room_h);

    if (m_bg_opacity > 0.0f) {
        glUniform1f(glGetUniformLocation(m_map_shader_program, "u_alpha"), m_bg_opacity);
        DrawRoomQuads(0.0f);
    }

    // The foreground layer is offset by -32px in X (1 block) in Landstalker's engine.
    if (m_fg_map_tex_id && m_fg_opacity > 0.0f) {
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, m_fg_map_tex_id);
        glUniform1f(glGetUniformLocation(m_map_shader_program, "u_alpha"), m_fg_opacity);
        DrawRoomQuads(-32.0f);
    }

    glUseProgram(0);
}

void MapRenderer::RenderBackgroundOnly() {
    RenderBackgroundWithOpacity(1.0f);
}

void MapRenderer::RenderBackgroundWithOpacity(float alpha) {
    if (!m_block_count || !m_map_tex_id || !m_map_shader_program) {
        return;
    }

    BindMapShaderState(m_map_tex_id, (float)m_room_w, (float)m_room_h);
    glUniform1f(glGetUniformLocation(m_map_shader_program, "u_alpha"), std::clamp(alpha, 0.0f, 1.0f));
    DrawRoomQuads(0.0f);
    glUseProgram(0);
}

void MapRenderer::RenderForegroundOnly() {
    RenderForegroundWithOpacity(1.0f);
}

void MapRenderer::RenderForegroundWithOpacity(float alpha) {
    if (!m_block_count || !m_fg_map_tex_id || !m_map_shader_program) {
        return;
    }

    BindMapShaderState(m_fg_map_tex_id, (float)m_room_w, (float)m_room_h);
    glUniform1f(glGetUniformLocation(m_map_shader_program, "u_alpha"), std::clamp(alpha, 0.0f, 1.0f));
    DrawRoomQuads(-32.0f);
    glUseProgram(0);
}

void MapRenderer::RenderPriorityHighlight(Tilemap3D::Layer layer, float r, float g, float b, float alpha) {
    GLuint map_tex_id = layer == Tilemap3D::Layer::FG ? m_fg_map_tex_id : m_map_tex_id;
    if (!m_block_count || !map_tex_id || !m_map_shader_program) {
        return;
    }

    BindMapShaderState(map_tex_id, (float)m_room_w, (float)m_room_h);
    glUniform1i(glGetUniformLocation(m_map_shader_program, "u_require_priority"), 1);
    glUniform1i(glGetUniformLocation(m_map_shader_program, "u_highlight_priority"), 1);
    glUniform4f(glGetUniformLocation(m_map_shader_program, "u_highlight_color"), r, g, b, alpha);
    DrawRoomQuads(layer == Tilemap3D::Layer::FG ? -32.0f : 0.0f);

    glUniform1i(glGetUniformLocation(m_map_shader_program, "u_require_priority"), 0);
    glUniform1i(glGetUniformLocation(m_map_shader_program, "u_highlight_priority"), 0);
    glUseProgram(0);
}

void MapRenderer::RenderBlockPreviews(const std::vector<BlockPreview>& cells, Tilemap3D::Layer layer,
                                      float opacity, bool highlight) {
    if (cells.empty() || !m_map_shader_program || !m_block_count) return;
    // The map shader looks up a 10-bit block ID at each texture coordinate.
    // A fixed 32x32 identity map lets an entire preview share a single draw.
    constexpr int side = 32;
    if (!m_editor_preview_map_tex_id) {
        std::vector<uint8_t> ids(side * side * 4, 0);
        for (int id = 0; id < side * side; ++id) {
            ids[id * 4] = id & 0xff;
            ids[id * 4 + 1] = id >> 8;
        }
        glGenTextures(1, &m_editor_preview_map_tex_id);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, m_editor_preview_map_tex_id);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, side, side, 0, GL_RGBA, GL_UNSIGNED_BYTE, ids.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    }
    const bool fg = layer == Tilemap3D::Layer::FG;
    BindMapShaderState(m_editor_preview_map_tex_id, side, side);
    glUniform1f(glGetUniformLocation(m_map_shader_program, "u_alpha"), opacity);
    auto draw = [&]() {
        glBegin(GL_QUADS);
        for (const auto& cell : cells) {
            const float x = 32.0f * (cell.x - cell.y) + (fg ? 480.0f : 512.0f);
            const float y = 16.0f * (cell.x + cell.y) + 100.0f;
            const float u = cell.block % side, v = cell.block / side;
            glTexCoord2f(u, v); glVertex2f(x, y);
            glTexCoord2f(u + 1, v); glVertex2f(x + 32, y);
            glTexCoord2f(u + 1, v + 1); glVertex2f(x + 32, y + 32);
            glTexCoord2f(u, v + 1); glVertex2f(x, y + 32);
        }
        glEnd();
    };
    draw();
    if (highlight) {
        glUniform1f(glGetUniformLocation(m_map_shader_program, "u_alpha"), 1.0f);
        glUniform1i(glGetUniformLocation(m_map_shader_program, "u_require_priority"), 1);
        glUniform1i(glGetUniformLocation(m_map_shader_program, "u_highlight_priority"), 1);
        glUniform4f(glGetUniformLocation(m_map_shader_program, "u_highlight_color"),
                    fg ? 0.0f : 1.0f, fg ? 0.95f : 0.0f, fg ? 1.0f : 0.0f, 0.5f);
        draw();
    }
    glUseProgram(0);
}

void MapRenderer::BuildForegroundCoverageStencil() {
    if (!m_block_count || !m_fg_map_tex_id || !m_map_shader_program) {
        return;
    }

    BindMapShaderState(m_fg_map_tex_id, (float)m_room_w, (float)m_room_h);
    glUniform1i(glGetUniformLocation(m_map_shader_program, "u_require_priority"), 1);

    // This pass writes only to stencil (no color) for FG-priority pixels.
    // Later passes can test bit 0x04 to know a sprite fragment is behind FG.
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    glEnable(GL_STENCIL_TEST);
    glStencilMask(0x04);
    glStencilFunc(GL_ALWAYS, 0x04, 0x04);
    glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);

    DrawRoomQuads(-32.0f);

    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glStencilMask(0xFF);
    glDisable(GL_STENCIL_TEST);
    glUseProgram(0);
}

void MapRenderer::InitShaders() {
    m_map_shader_program = CompileShaderProgram("map.vert", GpuShaders::kMapVertex, "map.frag", GpuShaders::kMapFragment);
}
