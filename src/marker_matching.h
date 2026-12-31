// Finds the monster a marker belongs to.
//
// The game's marker list (marker_entries.h) is asked first. If it has no answer, movement decides: a marker moves the
// way its monster moves. Each time a marker has moved a few pixels, every monster gets points for moving in the same
// direction. The markers are then given to different monsters, best score first. A marker without enough points shows
// a "?", never a guess.
#pragma once

#include "forge_api.h"
#include "game_memory.h"
#include "plugin_state.h"
#include "options.h"
#include "map_state.h"
#include "marker_entries.h"

namespace {

constexpr int kMaxMonsters = 8;
// Points needed to get a monster, bonus for the monster a marker already has, and the lowest score.
constexpr float kMinEvidence = 8.0f, kSwitchBonus = 12.0f, kHoldFloor = 40.0f;
// ref_x, ref_y, ref_world: where the marker and all monsters were when the score last changed. key: the sprite plus
// how many times it was drawn before in this frame. The animation will not do, because two monsters in one area share
// it.
struct Marker {
    u32 key, anim;
    float ref_x, ref_y, ref_world[8][2];
    float score[8];
    int has_reference, monster;
    u32 frame;
};

// Each view of the map has markers of its own.
Marker g_markers[2][8];
// The markers of the view that is being drawn.
#define VIEW_MARKERS (g_markers[g_in_area_view ? 1 : 0])
struct SpriteUse {
    u32 sprite, frame;
    int count;
};
SpriteUse g_sprite_uses[2][16];
// How many times this sprite was already drawn in this frame, in this view.
int SpriteDrawIndex(u32 sprite) {
    SpriteUse* t = g_sprite_uses[g_in_area_view ? 1 : 0];
    int free_i = -1;
    for (int i = 0; i < 16; i++) {
        if (t[i].sprite == sprite) {
            if (t[i].frame != g_frame) {
                t[i].frame = g_frame;
                t[i].count = 0;
            }
            return t[i].count++;
        }
        if (free_i < 0 && (!t[i].sprite || g_frame - t[i].frame > 600)) free_i = i;
    }
    if (free_i < 0) free_i = 0;
    t[free_i].sprite = sprite;
    t[free_i].frame = g_frame;
    t[free_i].count = 1;
    return 0;
}

// A monster only known from the HUD icon has no object, and so no position.
void MonsterPosition(int q, float* x, float* z) {
    if (!IsPointer(g_monster_object[q]) || (ReadU32(g_monster_object[q]) - g_main) >= 0x1900000u) {
        *x = *z = 0.0f;
        return;
    }
    *x = ReadFloat(g_monster_object[q] + 0x40);
    *z = ReadFloat(g_monster_object[q] + 0x48);
}

void ResetReference(Marker* mk, float x, float y, int n) {
    mk->ref_x = x;
    mk->ref_y = y;
    mk->has_reference = 1;
    for (int q = 0; q < n; q++) MonsterPosition(q, &mk->ref_world[q][0], &mk->ref_world[q][1]);
}

// Returns the monster, -1 = none.
int MatchByMovement(u32 key, u32 anim, float x, float y) {
    u32 now = g_frame;
    int i, slot = -1, free_slot = -1, monsters = g_monster_count > kMaxMonsters ? kMaxMonsters : g_monster_count;
    for (i = 0; i < 8; i++) {
        if (VIEW_MARKERS[i].key == key) slot = i;
        if (free_slot < 0 && (VIEW_MARKERS[i].key == 0 || now - VIEW_MARKERS[i].frame > kMarkerTimeout)) free_slot = i;
    }
    if (slot < 0) {
        if (free_slot < 0) return -1;
        slot = free_slot;
        memset(&VIEW_MARKERS[slot], 0, sizeof(Marker));
        VIEW_MARKERS[slot].key = key;
        VIEW_MARKERS[slot].monster = -1;
        LogInfo("new %s marker slot %d: piece/key %08x anim id %u at %d,%d (%d monsters known)",
                g_in_area_view ? "zoom" : "mini", slot, key, ReadU32(anim + 4), (int)x, (int)y, monsters);
    }
    Marker* mk = &VIEW_MARKERS[slot];
    g_last_slot = slot;
    mk->anim = anim;
    mk->frame = now;
    if (monsters < 1) return -1;
    if (!mk->has_reference)
        ResetReference(mk, x, y, monsters);
    else {
        float dx = x - mk->ref_x, dy = y - mk->ref_y, d2 = dx * dx + dy * dy;
        // A jump of more than 40 pixels is not a movement.
        if (d2 > 1600.0f)
            ResetReference(mk, x, y, monsters);
        else if (d2 > 9.0f) {
            float len = SquareRoot(d2);
            for (int q = 0; q < monsters; q++) {
                float world_x, world_z;
                MonsterPosition(q, &world_x, &world_z);
                float world_dx = world_x - mk->ref_world[q][0], world_dz = world_z - mk->ref_world[q][1],
                      world_d2 = world_dx * world_dx + world_dz * world_dz;
                if (world_d2 > 1.0f) {
                    float s = mk->score[q] + len * (dx * world_dx + dy * world_dz) / (len * SquareRoot(world_d2));
                    // Limited, because the map scrolls with the hunter and a single step says little.
                    mk->score[q] = s < -kHoldFloor ? -kHoldFloor : s > 300.0f ? 300.0f : s;
                }
            }
            ResetReference(mk, x, y, monsters);
        }
    }
    int active[8], active_count = 0, assigned[8], taken[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    for (i = 0; i < 8; i++)
        if (VIEW_MARKERS[i].key && now - VIEW_MARKERS[i].frame < kMarkerTimeout) active[active_count++] = i;
    for (i = 0; i < active_count; i++) assigned[i] = -1;
    // One marker and one monster: nothing to find out.
    if (active_count == 1 && monsters == 1) {
        assigned[0] = 0;
        taken[0] = 1;
    }
    for (;;) {
        float best_value = -1e30f;
        int best_marker = -1, best_monster = -1;
        for (i = 0; i < active_count; i++) {
            if (assigned[i] != -1) continue;
            for (int q = 0; q < monsters; q++) {
                if (taken[q]) continue;
                float score = VIEW_MARKERS[active[i]].score[q];
                bool is_current = VIEW_MARKERS[active[i]].monster == q;
                // A monster once assigned is kept through bad steps, so that the icon does not flicker to "?".
                if (score < kMinEvidence && !(is_current && score > -kHoldFloor + 1.0f)) continue;
                float value = score + (is_current ? kSwitchBonus : 0.0f);
                if (is_current && score < kMinEvidence) value = kSwitchBonus + (score < 0 ? 0.0f : score);
                if (value > best_value) {
                    best_value = value;
                    best_marker = i;
                    best_monster = q;
                }
            }
        }
        if (best_marker < 0) break;
        assigned[best_marker] = best_monster;
        taken[best_monster] = 1;
    }
    for (i = 0; i < active_count; i++) {
        Marker* o = &VIEW_MARKERS[active[i]];
        int monster = assigned[i];
        if (o->monster != monster)
            LogInfo("match: %s marker slot %d (key %08x, anim id %u) -> %s (monster %d, em %d key %08x, score %d)",
                    g_in_area_view ? "zoom" : "mini", active[i], o->key, ReadU32(o->anim + 4),
                    monster >= 0 ? "monster" : "no monster (? icon)", monster,
                    monster >= 0 ? g_monster_species[monster] : -1, monster >= 0 ? g_monster_key[monster] : 0,
                    monster >= 0 ? (int)o->score[monster] : 0);
        o->monster = monster;
    }
    return mk->monster >= 0 && mk->monster < monsters ? mk->monster : -1;
}

bool g_matched_by_entry; // the last answer came from the game's list
int MonsterForMarker(u32 key, u32 anim, float x, float y) {
    int by_movement = MatchByMovement(key, anim, x, y);
    g_matched_by_entry = false;
    int how = 0;
    MarkerEntry* entry = FindMarkerEntry(anim, &how);
    if (!entry) return by_movement;
    int result;
    if (!entry->enemy)
        result = -1;
    else {
        result = MonsterOfEntry(entry);
        if (result < 0) {
            // A monster we don't know yet: look for new ones, but not every frame.
            static u32 last_scan;
            if (g_enemy_singleton && g_frame - last_scan > 20) {
                last_scan = g_frame;
                ScanEnemies();
                result = MonsterOfEntry(entry);
            }
        }
        if (result < 0) return by_movement;
    }
    g_matched_by_entry = true;
    const int view = g_in_area_view ? 1 : 0, slot = g_last_slot & 7;
    static u32 last_enemy[2][8], last_pane[2][8];
    static int last_result[2][8], last_by_movement[2][8];
    if (last_enemy[view][slot] != entry->enemy || last_pane[view][slot] != entry->pane_id ||
        last_result[view][slot] != result || last_by_movement[view][slot] != by_movement) {
        last_enemy[view][slot] = entry->enemy;
        last_pane[view][slot] = entry->pane_id;
        last_result[view][slot] = result;
        last_by_movement[view][slot] = by_movement;
        if (g_match_logs < 40) {
            ++g_match_logs;
            LogInfo(
                "link: %s slot %d anim id %u <- piece %u (panel %08x, %s) enemyIdx %d enemy %08x em %d -> monster slot "
                "%d (em %d) | movement says %d (em %d)",
                view ? "zoom" : "mini", slot, ReadU32(anim + 4), entry->pane_id, entry->panel,
                how == 1 ? "element pointer" : "element id", entry->enemy_index, entry->enemy, (int)(entry->key & 0xFF),
                result, result >= 0 && result < g_monster_count ? g_monster_species[result] : -1, by_movement,
                by_movement >= 0 && by_movement < g_monster_count ? g_monster_species[by_movement] : -1);
            if (by_movement >= 0 && by_movement != result)
                LogInfo(
                    "link disagrees: %s slot %d anim id %u: table says monster %d (em %d), movement says %d (em %d); "
                    "the table wins",
                    view ? "zoom" : "mini", slot, ReadU32(anim + 4), result,
                    result >= 0 && result < g_monster_count ? g_monster_species[result] : -1, by_movement,
                    by_movement < g_monster_count ? g_monster_species[by_movement] : -1);
        }
    }
    return result;
}

} // namespace
