// Finds the monsters of the quest in the game's enemy manager.
//
// Offsets in a monster object: position +0x40, path of its files +0x1364, status block with the HP +0x1428, identity
// key +0xB5F0.
#pragma once

#include "forge_api.h"
#include "game_memory.h"
#include "plugin_state.h"
#include "options.h"
#include "map_state.h"
#include "monster_tiles.h"
#include "marker_matching.h"

namespace {

// Reads what kind of monster it is, from the path of its files ("..\em\em085_00..") and its identity key.
void AddMonster(u32 object, bool by_path = false) {
    for (int i = 0; i < g_monster_count; i++)
        if (g_monster_object[i] == object) return;
    if (g_monster_count >= 8) return;
    int id = -1, variant = 0;
    u32 path_pointer = ReadU32(object + 0x1364);
    if (path_pointer >= 0x10000u) {
        char path[80];
        ReadText(path_pointer, path, sizeof path);
        for (int i = 0; i + 6 < 76 && path[i]; i++)
            if (path[i] == 'e' && path[i + 1] == 'm' && path[i + 2] >= '0' && path[i + 2] <= '9' &&
                path[i + 3] >= '0' && path[i + 3] <= '9' && path[i + 4] >= '0' && path[i + 4] <= '9') {
                id = (path[i + 2] - '0') * 100 + (path[i + 3] - '0') * 10 + (path[i + 4] - '0');
                if (path[i + 5] == '_' && path[i + 6] >= '0' && path[i + 6] <= '9') {
                    variant = path[i + 6] - '0';
                    if (path[i + 7] >= '0' && path[i + 7] <= '9') variant = variant * 10 + (path[i + 7] - '0');
                }
                break;
            }
    }
    u32 key = ReadU32(object + 0xB5F0);
    // No real key is this large. It is something else that only looked like a monster.
    if (key >= 0x2000u) return;
    if (id < 0) {
        id = (int)(key & 0xFF);
        variant = (int)((key >> 8) & 0xF);
    } else if ((int)(key & 0xFF) == id)
        variant = (int)((key >> 8) & 0xF);
    if (id <= 0) {
        static int nrej;
        if (nrej < 4) {
            ++nrej;
            LogInfo("object %08x looks like a monster but has no id (+0x1364 %08x key %08x)", object, path_pointer,
                    key);
        }
        return;
    }
    if (by_path && ((key >> 12) & 1)) return;
    if (g_monster_count == 1 && !g_monster_object[0]) {
        g_monster_count = 0;
        LogInfo("enemy scan found a monster: HUD-icon placeholder dropped");
    }
    g_monster_met[g_monster_count] = 0;
    g_monster_key[g_monster_count] = key;
    // A new monster has no earlier position, so all markers start to compare again.
    for (int view = 0; view < 2; view++)
        for (int i = 0; i < 8; i++) {
            g_markers[view][i].has_reference = 0;
            g_markers[view][i].score[g_monster_count] = 0.0f;
        }
    g_monster_species[g_monster_count] = id * 100 + variant;
    g_monster_object[g_monster_count] = object;
    g_monster_tile[g_monster_count] = TileOf(id, variant);
    LogInfo("monster object %08x (vptr main+%x) -> em %d variant %d (key %08x, %s) -> icon tile %d", object,
            ReadU32(object) - g_main, id, variant, key, (key >> 12) & 1 ? "small" : "large",
            g_monster_tile[g_monster_count]);
    g_monster_count++;
}

inline bool IsHeapPointer(u32 p) { return p >= 0x01000000u && p < 0xF0000000u && !(p & 3); }
// Does its file path contain "em" and three digits?
bool HasMonsterPath(u32 obj) {
    u32 q = ReadU32(obj + 0x1364);
    if (!IsHeapPointer(q)) return false;
    char t[80];
    ReadText(q, t, sizeof t);
    for (int k = 0; k + 5 < 76 && t[k]; k++)
        if (t[k] == 'e' && t[k + 1] == 'm' && t[k + 2] >= '0' && t[k + 2] <= '9' && t[k + 3] >= '0' &&
            t[k + 3] <= '9' && t[k + 4] >= '0' && t[k + 4] <= '9')
            return true;
    return false;
}

int g_enemy_scans;
bool g_quest_announced;
// Weakest test: something of the game's with a status block and the key of a large monster.
bool HasLargeMonsterKey(u32 obj, u32 vtable) {
    if (!IsGameVtable(vtable) || !IsHeapPointer(ReadU32(obj + 0x1428))) return false;
    u32 key = ReadU32(obj + 0xB5F0), id = key & 0xFF;
    return id >= 1 && id <= 250 && !(key & 0x1000);
}

// Looks at everything the manager points to, directly or through an array. Pass 0 accepts the vtable of the large
// monsters. Pass 1 also accepts a monster's file path, pass 2 a monster's key, if the passes before found nothing.
void ScanEnemies() {
    const u32 large_monster = g_main + kLargeMonsterVtable;
    int words = 0, by_vtable = 0, by_path = 0, by_key = 0;
    const int before = g_monster_count;
    for (int pass = 0; pass < 3; ++pass) {
        if (pass >= 2 && (by_vtable || by_path)) break;
        for (u32 off = 0; off < 0x2000; off += 4) {
            u32 p = ReadU32(g_enemy_singleton + off);
            if (!IsHeapPointer(p)) continue;
            if (pass == 0) ++words;
            u32 vtable = ReadU32(p);
            if (vtable == large_monster) {
                ++by_vtable;
                AddMonster(p);
                continue;
            }
            if (pass == 1 && IsGameVtable(vtable) && HasMonsterPath(p)) {
                ++by_path;
                AddMonster(p, true);
                continue;
            }
            if (pass == 2 && HasLargeMonsterKey(p, vtable)) {
                ++by_key;
                AddMonster(p);
                continue;
            }
            for (u32 i = 0; i < 64; i++) {
                u32 object = ReadU32(p + 4 * i);
                if (!IsHeapPointer(object)) continue;
                u32 object_vtable = ReadU32(object);
                if (object_vtable == large_monster) {
                    ++by_vtable;
                    AddMonster(object);
                } else if (pass == 1 && IsGameVtable(object_vtable) && HasMonsterPath(object)) {
                    ++by_path;
                    AddMonster(object, true);
                } else if (pass == 2 && HasLargeMonsterKey(object, object_vtable)) {
                    ++by_key;
                    AddMonster(object);
                }
            }
        }
    }
    if (g_enemy_scans < 4 || g_monster_count != before)
        LogInfo(
            "enemy scan %d: sQuest %08x sEnemy %08x, %d pointer words, %d by vtable, %d by path, %d by key, %d "
            "monsters known",
            g_enemy_scans, g_quest_singleton, g_enemy_singleton, words, by_vtable, by_path, by_key, g_monster_count);
    ++g_enemy_scans;
}

} // namespace
