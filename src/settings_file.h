// mapassist.ini in the save data. Names that older versions wrote are still understood or skipped.
#pragma once

#include "forge_api.h"
#include "options.h"
#include "map_state.h"
#include "text.h"
#include "save_files.h"
#include "game_textures.h"
#include "monster_tiles.h"

namespace {

void SaveSettings() {
    TextWriter o = {g_file_text, 0, kFileTextSize};
    g_file_text[0] = 0;
    Put(o,
        "; MapAssist (MHGURecomp plugin). Edited from Forge menu > Plugin UI > Map Assist, or by hand while the game "
        "is closed.\n[map]\n");
    Put(o, "; 1 = monsters are always marked on the map (menu: Always see monster)\nmark_position = ");
    PutNumber(o, opt_always_see_monster ? 1 : 0);
    Put(o, "\n; 1 = the map is shown automatically (menu: Always visible map)\nshow_map = ");
    PutNumber(o, opt_always_show_map ? 1 : 0);
    Put(o,
        "\n; 1 = a monster's marker on the map shows the quest target monster's icon (menu: Monster "
        "icon)\nmonster_icon = ");
    PutNumber(o, opt_monster_icon ? 1 : 0);
    Put(o,
        "\n; anim instance id(s) of the monster marker sprite, extra to the built-in 13..23 "
        "(area01..area11)\nmarker_ids =");
    for (u32 i = 0; i < opt_marker_id_count; ++i) {
        Put(o, i ? "," : " ");
        PutNumber(o, opt_marker_ids[i]);
    }
    Put(o, "\n; icon size on the map in canvas pixels (the original marker is 24)\nicon_size = ");
    PutNumber(o, (u32)opt_icon_size);
    Put(o,
        "\n; 1 = collectable spots are shown on the map, used-up ones grey (menu: Collectables on the "
        "map)\ncollectables = ");
    PutNumber(o, opt_collectables ? 1 : 0);
    Put(o, "\ncollect_gathering = ");
    PutNumber(o, opt_collect_category[0] ? 1 : 0);
    Put(o, "\ncollect_mining = ");
    PutNumber(o, opt_collect_category[1] ? 1 : 0);
    Put(o, "\ncollect_bugs = ");
    PutNumber(o, opt_collect_category[2] ? 1 : 0);
    Put(o, "\ncollect_fishing = ");
    PutNumber(o, opt_collect_category[3] ? 1 : 0);
    Put(o, "\n; collectable icon size in canvas pixels\ncollect_size_stage = ");
    PutNumber(o, (u32)opt_collect_size[0]);
    Put(o, "\n; 1 = the whole-stage minimap also shows the spots of the other areas\ncollect_other_areas = ");
    PutNumber(o, opt_collect_other_areas ? 1 : 0);
    Put(o, "\n; the kinds of gathering spots shown (collect_gathering = 1)");
    for (int i = 0; i < kGatherGroups; i++) {
        Put(o, "\n");
        Put(o, kGatherGroupKey[i]);
        Put(o, " = ");
        PutNumber(o, opt_gather_group[i] ? 1 : 0);
    }
    Put(o, "\ncollect_size_area = ");
    PutNumber(o, (u32)opt_collect_size[1]);
    Put(o, "\n; 1 = shown on the whole-stage minimap / on the area view\ncollect_stage_view = ");
    PutNumber(o, opt_collect_in_view[0] ? 1 : 0);
    Put(o, "\ncollect_area_view = ");
    PutNumber(o, opt_collect_in_view[1] ? 1 : 0);
    Put(o, "\n; 1 = used-up spots disappear instead of turning grey\ncollect_hide_used = ");
    PutNumber(o, opt_collect_hide_used ? 1 : 0);
    Put(o, "\n; 1 = a fading skull on the map icon of a monster that can be captured\ncapture_skull = ");
    PutNumber(o, opt_capture_skull ? 1 : 0);
    Put(o, "\n; 1 = draw the game's own icon textures, 0 = the mod's own copy (fallback)\ngame_textures = ");
    PutNumber(o, opt_game_textures ? 1 : 0);
    Put(o,
        "\n; the black outline behind the icon is always on (the old key outline is ignored); outline_size = how much "
        "bigger it is, in percent (1..100)\noutline_size = ");
    PutNumber(o, (u32)opt_outline_percent);
    Put(o,
        "\n; 1 = a black silhouette instead of the icon until the monster has been met (old name: "
        "hide_until_seen)\nsilhouette_until_met = ");
    PutNumber(o, opt_silhouette_until_met ? 1 : 0);
    Put(o,
        "\n; 1 = a ? icon until the monster has been met (wins over silhouette_until_met). Neither = the coloured icon "
        "always\nspoiler_safe = ");
    PutNumber(o, opt_question_mark_until_met ? 1 : 0);
    Put(o,
        "\n; where the HUD is anchored on screens wider than 16:9. 0 = automatic (read from the game: the port's "
        "UIAnchor). Only to override it: hundredths of an aspect ratio, 178 = middle 16:9, 1 = whole screen, 233 = "
        "21:9, 356 = 32:9\nui_anchor_aspect = ");
    PutNumber(o, (u32)opt_ui_anchor_aspect);
    Put(o,
        "\n; the port's AspectRatio in hundredths (21:9 = 233) when it is not the window's shape (the picture is then "
        "letterboxed in the window); 0 = same as the window\npicture_aspect = ");
    PutNumber(o, (u32)opt_picture_aspect);
    Put(o, "\n; 1 = log every marker-table handler call (debugging only; default 0)\ndebug_link = ");
    PutNumber(o, opt_debug_link ? 1 : 0);
    Put(o, "\n");
    bool ok = WriteSaveFile("mapassist.ini", o.length);
    forge_log(ok ? 1 : 3,
              ok ? "[MapAssist] settings saved" : "[MapAssist] settings: write failed (save data not mountable?)");
    g_settings_changed = false;
}

void ApplySetting(const char* key, const char* text) {
    int value = 0;
    bool negative = false;
    const char* p = text;
    if (*p == '-') negative = true, ++p;
    while (*p >= '0' && *p <= '9') value = value * 10 + (*p++ - '0');
    if (negative) value = -value;
    if (EqualsIgnoreCase(key, "mark_position"))
        opt_always_see_monster = value != 0;
    else if (EqualsIgnoreCase(key, "show_map"))
        opt_always_show_map = value != 0;
    else if (EqualsIgnoreCase(key, "monster_icon"))
        opt_monster_icon = value != 0;
    else if (EqualsIgnoreCase(key, "collectables"))
        opt_collectables = value != 0;
    else if (EqualsIgnoreCase(key, "collect_gathering"))
        opt_collect_category[0] = value != 0;
    else if (EqualsIgnoreCase(key, "collect_mining"))
        opt_collect_category[1] = value != 0;
    else if (EqualsIgnoreCase(key, "collect_bugs"))
        opt_collect_category[2] = value != 0;
    else if (EqualsIgnoreCase(key, "collect_fishing"))
        opt_collect_category[3] = value != 0;
    else if (EqualsIgnoreCase(key, "collect_other_areas"))
        opt_collect_other_areas = value != 0;
    else if (EqualsIgnoreCase(key, "collect_hide_used"))
        opt_collect_hide_used = value != 0;
    else if (EqualsIgnoreCase(key, "capture_skull"))
        opt_capture_skull = value != 0;
    else if (EqualsIgnoreCase(key, "game_textures"))
        opt_game_textures = value != 0;
    else if (EqualsIgnoreCase(key, "collect_size_stage"))
        opt_collect_size[0] = value < 4 ? 4 : value > 64 ? 64 : value;
    else if (EqualsIgnoreCase(key, "collect_size_area"))
        opt_collect_size[1] = value < 4 ? 4 : value > 64 ? 64 : value;
    else if (EqualsIgnoreCase(key, "collect_stage_view"))
        opt_collect_in_view[0] = value != 0;
    else if (EqualsIgnoreCase(key, "collect_area_view"))
        opt_collect_in_view[1] = value != 0;
    else if (EqualsIgnoreCase(key, "icon_size"))
        opt_icon_size = value < 8 ? 8 : value > 96 ? 96 : value;
    else if (EqualsIgnoreCase(key, "offset_x"))
        opt_icon_offset[0] = value < -600 ? -600 : value > 600 ? 600 : value;
    else if (EqualsIgnoreCase(key, "offset_y"))
        opt_icon_offset[1] = value < -600 ? -600 : value > 600 ? 600 : value;
    else if (EqualsIgnoreCase(key, "outline_size"))
        opt_outline_percent = value < 1 ? 1 : value > 100 ? 100 : value;
    else if (EqualsIgnoreCase(key, "silhouette_until_met") || EqualsIgnoreCase(key, "hide_until_seen"))
        opt_silhouette_until_met = value != 0;
    else if (EqualsIgnoreCase(key, "spoiler_safe"))
        opt_question_mark_until_met = value != 0;
    else if (EqualsIgnoreCase(key, "debug_link"))
        opt_debug_link = value != 0;
    else if (EqualsIgnoreCase(key, "picture_aspect"))
        opt_picture_aspect = value < 0 ? 0 : value > 1000 ? 1000 : value;
    else if (EqualsIgnoreCase(key, "ui_anchor_aspect"))
        opt_ui_anchor_aspect = value < 0 ? 0 : value > 1000 ? 1000 : value;
    else if (ContainsIgnoreCase(key, "gather_") && !ContainsIgnoreCase(key, "collect_")) {
        for (int i = 0; i < kGatherGroups; i++)
            if (EqualsIgnoreCase(key, kGatherGroupKey[i])) opt_gather_group[i] = value != 0;
    } else if (EqualsIgnoreCase(key, "marker_ids")) {
        opt_marker_id_count = 0;
        for (p = text; *p && opt_marker_id_count < 8;) {
            if (*p >= '0' && *p <= '9') {
                u32 id = 0;
                while (*p >= '0' && *p <= '9') id = id * 10 + (u32)(*p++ - '0');
                opt_marker_ids[opt_marker_id_count++] = id;
            } else
                ++p;
        }
    }
}

// Goes through the lines "name = value".
void ParseSettings(const char* t) {
    while (*t) {
        const char* line = t;
        while (*t && *t != '\n') ++t;
        const char* end = t;
        if (*t) ++t;
        while (line < end && (*line == ' ' || *line == '\t' || *line == '\r')) ++line;
        if (line == end || *line == ';' || *line == '#' || *line == '[') continue;
        const char* equals = line;
        while (equals < end && *equals != '=') ++equals;
        if (equals == end) continue;
        char key[32], value[64];
        const char* key_end = equals;
        while (key_end > line && (key_end[-1] == ' ' || key_end[-1] == '\t')) --key_end;
        u32 key_length = (u32)(key_end - line);
        if (key_length > 31) key_length = 31;
        memcpy(key, line, key_length);
        key[key_length] = 0;
        const char* value_start = equals + 1;
        while (value_start < end && (value_start[0] == ' ' || value_start[0] == '\t')) ++value_start;
        u32 value_length = (u32)(end - value_start);
        if (value_length > 63) value_length = 63;
        memcpy(value, value_start, value_length);
        value[value_length] = 0;
        ApplySetting(key, value);
    }
}

// 1 = done, -1 = the save data is not available yet, try again later
int LoadSettings() {
    int r = ReadSaveFile("mapassist.ini");
    if (r < 0) return -1;
    if (r == 1) {
        ParseSettings(g_file_text);
        LogInfo("settings loaded: monster_icon %d silhouette_until_met %d spoiler_safe %d outline_size %d icon_size %d",
                opt_monster_icon, opt_silhouette_until_met, opt_question_mark_until_met, opt_outline_percent,
                opt_icon_size);
    } else {
        SaveSettings();
        LogInfo("no settings file: defaults written");
    }
    LoadTileOverrides();
    return 1;
}

} // namespace
