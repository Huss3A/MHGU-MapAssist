// Draws the icons over the game with ImGui, in forge_onImGuiFreeRender.
#pragma once

#include <cimgui.h>
#include "forge_api.h"
#include "game_memory.h"
#include "plugin_state.h"
#include "options.h"
#include "map_state.h"
#include "monster_sheets.h"
#include "item_icons.h"
#include "collectables.h"
#include "marker_positions.h"

namespace {

// From the 1280 x 720 HUD to window pixels. scale = window pixels per HUD pixel.
//
// On a screen that is not 16:9 the PC port moves each piece of the HUD to an edge. It decides by the piece's layer and
// position. The icons have to follow the map, so these are the same rules as in the port.
void MapToWindow(const MarkerIcon& e, float window_w, float window_h, float* x, float* y, float* scale) {
    float window_aspect = window_w / window_h,
          picture_aspect = opt_picture_aspect > 0 ? (float)opt_picture_aspect / 100.0f : window_aspect;
    // The port never shows a picture narrower than 16:10, and takes nearly 16:9 for 16:9.
    if (picture_aspect < 1.6f) picture_aspect = 1.6f;
    if (Abs(picture_aspect - 16.0f / 9.0f) < 0.01f) picture_aspect = 16.0f / 9.0f;
    float picture_w = window_w, picture_h = window_h, picture_x = 0.0f, picture_y = 0.0f;
    if (picture_aspect >= window_aspect) {
        picture_h = window_w / picture_aspect;
        picture_y = (window_h - picture_h) * 0.5f;
    } else {
        picture_w = window_h * picture_aspect;
        picture_x = (window_w - picture_w) * 0.5f;
    }
    float anchor_aspect = opt_ui_anchor_aspect == 0
                              ? (g_hud_canvas_width ? (float)g_hud_canvas_width / 720.0f : 16.0f / 9.0f)
                          : opt_ui_anchor_aspect == 1 ? picture_aspect
                                                      : (float)opt_ui_anchor_aspect / 100.0f;
    if (anchor_aspect > picture_aspect) anchor_aspect = picture_aspect;
    // Narrower than 16:9: the full width is used, and pieces move up or down.
    if (picture_aspect < 16.0f / 9.0f - 0.01f) {
        *scale = picture_w / 1280.0f;
        *x = picture_x + e.center_x * *scale;
        int vertical = 1; // 0 = top, 1 = middle, 2 = bottom
        float layer = e.layer;
        // Layers above 180 belong to the 3D picture and are not moved.
        if (layer > 180.0f) {
            *y = picture_y + e.center_y * picture_h / 720.0f;
            return;
        }
        if (layer < 95.0f)
            vertical = e.origin_y < 240.0f ? 0 : e.origin_y > 480.0f ? 2 : 1;
        else if (Abs(layer - 96.0f) < 0.5f)
            vertical = e.origin_y < 360.0f ? 0 : 2;
        else if (Abs(layer - 97.0f) < 0.5f || Abs(layer - 98.0f) < 0.5f)
            vertical = e.origin_y > 650.0f ? 2 : 0;
        else if (Abs(layer - 100.0f) < 0.5f)
            vertical = ((e.origin_x > 1000.0f && e.origin_y < 360.0f) || e.origin_y < 10.0f) ? 0 : 2;
        else if (Abs(layer - 103.0f) < 0.5f)
            vertical = (e.origin_y < 500.0f && e.origin_x < 900.0f) ? 0 : 2;
        else if (Abs(layer - 105.0f) < 0.5f)
            vertical = 0;
        else
            vertical = e.origin_y < 240.0f ? 0 : e.origin_y > 480.0f ? 2 : 1;
        *y = vertical == 0   ? picture_y + e.center_y * *scale
             : vertical == 2 ? picture_y + picture_h - (720.0f - e.center_y) * *scale
                             : picture_y + picture_h * 0.5f + (e.center_y - 360.0f) * *scale;
        return;
    }
    *scale = picture_h / 720.0f;
    int anchor = 2; // 0 = left, 1 = right, 2 = middle
    if (e.layer > 180.0f) {
        *x = picture_x + e.center_x * picture_w / 1280.0f;
        *y = picture_y + e.center_y * *scale;
        return;
    }
    if (Abs(e.layer - 105.0f) < 0.5f || Abs(e.layer - 100.0f) < 0.5f)
        anchor = 1;
    else if (Abs(e.layer - 103.0f) < 0.5f)
        anchor = (e.origin_y < 500.0f && e.origin_x < 900.0f) ? 0 : 1;
    else
        anchor = e.origin_x <= 430.0f ? 0 : e.origin_x >= 650.0f ? 1 : 2;
    float left = picture_x + (picture_w - anchor_aspect * picture_h) * 0.5f,
          right = picture_x + (picture_w + anchor_aspect * picture_h) * 0.5f;
    *x = anchor == 0   ? left + e.center_x * *scale
         : anchor == 1 ? right - (1280.0f - e.center_x) * *scale
                       : picture_x + picture_w * 0.5f + (e.center_x - 640.0f) * *scale;
    *y = picture_y + e.center_y * *scale;
}

// A small skull around (x, y) with radius r.
void DrawSkull(ImDrawList* dl, float x, float y, float r, u32 alpha) {
    const u32 ink = alpha << 24, bone = (alpha << 24) | 0x00E8F4FFu;
    const float edge = r * 0.22f;
    ImDrawList_AddCircleFilled(dl, Vec2(x, y - r * 0.15f), r + edge, ink, 16);
    ImDrawList_AddRectFilled(dl, Vec2(x - r * 0.62f - edge, y + r * 0.35f),
                             Vec2(x + r * 0.62f + edge, y + r * 1.15f + edge), ink, edge, 0);
    ImDrawList_AddCircleFilled(dl, Vec2(x, y - r * 0.15f), r, bone, 16);
    ImDrawList_AddRectFilled(dl, Vec2(x - r * 0.62f, y + r * 0.35f), Vec2(x + r * 0.62f, y + r * 1.15f), bone, edge, 0);
    ImDrawList_AddCircleFilled(dl, Vec2(x - r * 0.42f, y - r * 0.08f), r * 0.3f, ink, 10);
    ImDrawList_AddCircleFilled(dl, Vec2(x + r * 0.42f, y - r * 0.08f), r * 0.3f, ink, 10);
    ImDrawList_AddCircleFilled(dl, Vec2(x, y + r * 0.34f), r * 0.14f, ink, 8);
    // the gaps between the teeth
    for (int i = -1; i <= 1; i += 2)
        ImDrawList_AddRectFilled(dl, Vec2(x + (float)i * r * 0.22f - r * 0.06f, y + r * 0.72f),
                                 Vec2(x + (float)i * r * 0.22f + r * 0.06f, y + r * 1.15f), ink, 0.0f, 0);
}

// The spots whose map was drawn in the last frames.
void DrawCollectables(ImDrawList* dl, float window_w, float window_h) {
    for (int view = 0; view < 2; view++) {
        const SpotFrame frame = g_spot_frames[view];
        if (!frame.frame || g_frame - frame.frame > 3 || !opt_collect_in_view[view]) continue;
        for (int i = 0; i < frame.count; i++) {
            MarkerIcon e = {};
            e.center_x = frame.spots[i].center_x;
            e.center_y = frame.spots[i].center_y;
            e.origin_x = frame.origin_x;
            e.origin_y = frame.origin_y;
            e.layer = frame.layer;
            float x, y, scale;
            MapToWindow(e, window_w, window_h, &x, &y, &scale);
            float half = (float)opt_collect_size[view] * frame.scale * scale * 0.5f;
            DrawItemIcon(dl, frame.spots[i].item, x - half, y - half, x + half, y + half, frame.spots[i].used != 0);
        }
    }
}

float g_skull_time; // seconds, 0 to 2
// Drawing thread, once per frame.
void DrawMapIcons() {
    if (!g_in_quest || (!opt_monster_icon && !opt_collectables)) return;
    RegisterGameTextures();
    if (opt_collectables) LoadItemIcons();
    if (g_sheet0_texture) PrepareMonsterSheet(g_sheet0_texture, 0);
    if (g_sheet1_texture) PrepareMonsterSheet(g_sheet1_texture, 1);
    // Asked for every frame: the PC port can only remember so many of these.
    ImDrawList* dl = igGetBackgroundDrawList_Nil();
    ImGuiIO* io = igGetIO_Nil();
    if (!dl || !io) return;
    float window_w = io->DisplaySize.x, window_h = io->DisplaySize.y;
    if (window_h < 1.0f || window_w < 1.0f) return;
    if (io->DeltaTime > 0.0f && io->DeltaTime < 0.5f) g_skull_time += io->DeltaTime;
    while (g_skull_time >= 2.0f) g_skull_time -= 2.0f;
    if (opt_collectables) DrawCollectables(dl, window_w, window_h);
    if (opt_monster_icon)
        for (int view = 0; view < 2; view++)
            for (int slot = 0; slot < 8; slot++) {
                const MarkerIcon e = g_marker_icons[view][slot];
                if (!e.frame || g_frame - e.frame > 3) continue;
                int sheet = e.tile / kTilesPerSheet, tile = e.tile - sheet * kTilesPerSheet;
                if (!IsSheetReady(sheet) || tile < 0) continue;
                float uv[4], x, y, scale;
                TileUv(sheet, tile, uv);
                MapToWindow(e, window_w, window_h, &x, &y, &scale);
                float half_w = e.width * scale * 0.5f, half_h = e.height * scale * 0.5f,
                      outline = 1.0f + (float)opt_outline_percent / 100.0f;
                ImTextureRef_c texture = SheetTextureRef(sheet);
                ImDrawList_AddImage(dl, texture, Vec2(x - half_w * outline, y - half_h * outline),
                                    Vec2(x + half_w * outline, y + half_h * outline), Vec2(uv[0], uv[1]),
                                    Vec2(uv[2], uv[3]), 0xFF000000u);
                ImDrawList_AddImage(dl, texture, Vec2(x - half_w, y - half_h), Vec2(x + half_w, y + half_h),
                                    Vec2(uv[0], uv[1]), Vec2(uv[2], uv[3]),
                                    e.style == kStyleSilhouette ? 0xFF000000u : 0xFFFFFFFFu);
                // At the top right of the icon, fading in and out every two seconds.
                if (opt_capture_skull && e.capturable) {
                    u32 t = (u32)(g_skull_time * 30.0f), rise = t < 30 ? t : 60 - t;
                    DrawSkull(dl, x + half_w * 0.8f, y - half_h * 0.8f, half_w * 0.45f,
                              40 + (rise > 30 ? 30 : rise) * 215 / 30);
                }
                if (g_frame - g_icon_log_frame > 900) {
                    g_icon_log_frame = g_frame;
                    LogInfo(
                        "icon drawn: %s slot %d canvas %d,%d z %d -> window %d,%d (screen %dx%d ui %d/100) tile %d "
                        "state %d",
                        view ? "zoom" : "mini", slot, (int)e.center_x, (int)e.center_y, (int)e.layer, (int)x, (int)y,
                        (int)window_w, (int)window_h, (int)(scale * 100.0f), e.tile, e.style);
                }
            }
}

// The marker is also shrunk here, so that it is not seen in its very first frame.
u32 Hook_DrawSprite(u32 a, u32 b, u32 c, u32 d) {
    if (g_in_quest && opt_monster_icon && g_layout && g_in_map && g_katlib_state->in > 0 &&
        ReadU32(a) == g_main + kSpriteVtable && ReadFloat(a + kSpriteWidth) == 24.0f &&
        ReadFloat(a + kSpriteHeight) == 24.0f && IsMonsterMarker(a, CurrentAnim()))
        ShrinkMarker(a);
    u32 r = g_orig_draw_sprite(a, b, c, d);
    PlaceSpots(a, b);
    AfterSpriteDraw(a, b);
    return r;
}

} // namespace
