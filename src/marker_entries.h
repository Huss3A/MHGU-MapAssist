// The game's own list of markers. Three functions of the map HUD update a marker each (kMarkerHandlerA to C in
// marker_hooks.h), called with the panel, a table entry with the monster's index, and the number of the pane to move.
// This says exactly which monster a marker belongs to. The hooks write the calls down here; when a marker is drawn,
// its pane leads to the monster.
#pragma once

#include "forge_api.h"
#include "game_memory.h"
#include "plugin_state.h"
#include "options.h"
#include "map_state.h"

namespace {

// pane = the GUI object that is moved, handler = the function that did it, frame = when.
struct MarkerEntry {
    u32 panel, pane_id, handler, enemy, key, pane, pane_anim_id, frame;
    int enemy_index;
};
MarkerEntry g_marker_entries[32];
int g_entry_logs, g_match_logs;
// {panel, 1 = whole stage / 2 = area view}, learned when a pane is found.
u32 g_panel_views[8][2];
constexpr u32 kEntryTimeout = 120;
void ResetMarkerEntries() {
    memset(g_marker_entries, 0, sizeof(g_marker_entries));
    memset(g_panel_views, 0, sizeof(g_panel_views));
    g_entry_logs = 0;
    g_match_logs = 0;
}

// The pane with this number. The game keeps them in two arrays, split at container +0x298.
u32 FindPane(u32 panel, u32 pane_id) {
    u32 container = IsPointer(panel) ? ReadU32(panel + 0x24) : 0;
    if (!IsPointer(container)) return 0;
    u32 split = ReadU32(container + 0x298), array;
    if (pane_id < split)
        array = ReadU32(container + 0xF8);
    else {
        array = ReadU32(container + 0x294);
        pane_id -= split;
    }
    if (!IsPointer(array) || pane_id > 4096) return 0;
    u32 pane = ReadU32(array + 4 * pane_id);
    return IsPointer(pane) ? pane : 0;
}

void NoteMarkerEntry(u32 handler, u32 panel, u32 entry, u32 pane_id) {
    int enemy_index = -1;
    u32 enemy = 0, key = 0;
    int area = -1;
    if (IsPointer(entry)) enemy_index = (int)ReadU32(entry + 0x10);
    if (g_enemy_singleton && IsPointer(g_enemy_singleton) && enemy_index >= 0 && enemy_index <= 9)
        enemy = ReadU32(g_enemy_singleton + 0x1C + 4 * (u32)enemy_index);
    if (IsPointer(enemy)) {
        key = ReadU32(enemy + 0xB5F0);
        area = (int)ReadU8(enemy + 0x1054);
    } else
        enemy = 0;
    MarkerEntry* r = 0;
    int oldest = 0;
    for (int i = 0; i < 32; i++) {
        if (g_marker_entries[i].handler && g_marker_entries[i].panel == panel &&
            g_marker_entries[i].pane_id == pane_id) {
            r = &g_marker_entries[i];
            break;
        }
        if (g_marker_entries[i].frame < g_marker_entries[oldest].frame) oldest = i;
    }
    bool changed = false;
    if (!r) {
        r = &g_marker_entries[oldest];
        changed = true;
    } else if (r->handler != handler || r->enemy_index != enemy_index || r->enemy != enemy || r->key != key)
        changed = true;
    u32 pane = FindPane(panel, pane_id);
    r->panel = panel;
    r->pane_id = pane_id;
    r->handler = handler;
    r->enemy_index = enemy_index;
    r->enemy = enemy;
    r->key = key;
    r->pane = pane;
    r->pane_anim_id = pane ? ReadU32(pane + 4) : 0xFFFFFFFFu;
    r->frame = g_frame;
    if (changed && opt_debug_link && g_entry_logs < 60) {
        ++g_entry_logs;
        LogInfo(
            "link: handler %x panel %08x piece %u elem %08x (id %u) enemyIdx %d enemy %08x em %d variant %d key %08x "
            "zone %d",
            handler, panel, pane_id, pane, r->pane_anim_id, enemy_index, enemy, (int)(key & 0xFF),
            (int)((key >> 8) & 0xF), key, area);
    }
}

// The entry of the marker that is being drawn. *how: 1 = its pane is being drawn (certain), 2 = only its id fits, and
// no other entry's does.
MarkerEntry* FindMarkerEntry(u32 anim, int* how) {
    u32 now = g_frame;
    const int depth = g_katlib_state->in < 16 ? g_katlib_state->in : 16;
    MarkerEntry* match = 0;
    for (int i = 0; i < 32; i++) {
        MarkerEntry* r = &g_marker_entries[i];
        if (!r->handler || !r->pane || now - r->frame > kEntryTimeout) continue;
        bool is_drawn = r->pane == anim;
        for (int q = 0; q < depth && !is_drawn; q++) is_drawn = g_katlib_state->inst[q] == r->pane;
        if (is_drawn) {
            *how = 1;
            for (int z = 0; z < 8; z++)
                if (g_panel_views[z][0] == r->panel || !g_panel_views[z][0]) {
                    g_panel_views[z][0] = r->panel;
                    g_panel_views[z][1] = g_in_area_view ? 2 : 1;
                    break;
                }
            return r;
        }
    }
    u32 anim_id = ReadU32(anim + 4);
    int matches = 0;
    for (int i = 0; i < 32; i++) {
        MarkerEntry* r = &g_marker_entries[i];
        if (!r->handler || !r->pane || r->pane_anim_id != anim_id || now - r->frame > kEntryTimeout) continue;
        u32 kind = 0;
        for (int z = 0; z < 8; z++)
            if (g_panel_views[z][0] == r->panel) kind = g_panel_views[z][1];
        if (kind && kind != (g_in_area_view ? 2u : 1u)) continue;
        match = r;
        ++matches;
    }
    if (matches == 1) {
        *how = 2;
        return match;
    }
    return 0;
}

// (in monsters.h)
void ScanEnemies();
// Index of the entry's monster, -1 = not known. By its object, or by its key if the object is gone.
int MonsterOfEntry(MarkerEntry* r) {
    for (int j = 0; j < g_monster_count; j++)
        if (g_monster_object[j] == r->enemy) return j;
    for (int j = 0; j < g_monster_count; j++)
        if (!g_monster_object[j] && g_monster_key[j] == r->key && r->key) return j;
    return -1;
}

} // namespace
