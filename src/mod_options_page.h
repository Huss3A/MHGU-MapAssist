// Optional: a "Map Assist" page in the game's own Options window, under Mod Options. It needs Purple-lib by
// PurplefinNeptuna (purplelib.h). The plugin does not link to it: Purple-lib finds purplelib_on_register
// (mapassist.cpp) by name.
#pragma once

#include "forge_api.h"
#include "purplelib.h"
#include "plugin_state.h"
#include "options.h"

namespace {

namespace mod_options_page {
const char* const kOffOnLabels[] = {"Off", "On"};
const char* const kUsedSpotLabels[] = {"Grey", "Hidden"};
const char* const kBeforeMetLabels[] = {"Full icon", "Silhouette", "? icon"};

const char* Title(void*, uint32_t) { return "Map Assist"; }
bool DescribeRow(void*, uint32_t, uint32_t i, PurpleLibOptionRow* o) {
    switch (i) {
    case 0:
        o->name = "Always see monster";
        o->help = "Monsters are always marked on the map.";
        o->labels = kOffOnLabels;
        o->label_count = 2;
        return true;
    case 1:
        o->name = "Always visible map";
        o->help = "The map is shown automatically.";
        o->labels = kOffOnLabels;
        o->label_count = 2;
        return true;
    case 2:
        o->name = "Monster icon";
        o->help = "A monster's map marker shows its icon.";
        o->labels = kOffOnLabels;
        o->label_count = 2;
        return true;
    case 3:
        o->name = "Before met";
        o->help = "Icon shown until the monster has been met.";
        o->labels = kBeforeMetLabels;
        o->label_count = 3;
        return true;
    case 4:
        o->name = "Icon size";
        o->help = "Icon size on the map (the game's marker is 24).";
        o->kind = PURPLELIB_ROW_NUMBERS;
        o->value_count = 89;
        o->first = 8;
        o->step = 1;
        o->flags = PURPLELIB_ROW_NO_WRAP;
        return true;
    case 5:
        o->name = "Outline size";
        o->help = "Black outline, percent bigger than the icon.";
        o->kind = PURPLELIB_ROW_NUMBERS;
        o->value_count = 100;
        o->first = 1;
        o->step = 1;
        o->suffix = "%";
        o->flags = PURPLELIB_ROW_NO_WRAP;
        return true;
    case 6:
        o->name = "Collectables";
        o->help = "Gathering, mining, bug and fishing spots on the map. Used-up spots are grey.";
        o->labels = kOffOnLabels;
        o->label_count = 2;
        return true;
    case 7:
        o->name = "Used-up spots";
        o->help = "What an emptied collectable spot looks like on the map.";
        o->labels = kUsedSpotLabels;
        o->label_count = 2;
        return true;
    case 8:
        o->name = "Capture skull";
        o->help = "A fading skull on the icon of a monster that can be captured.";
        o->labels = kOffOnLabels;
        o->label_count = 2;
        return true;
    default: return false;
    }
}

// Values count from 0. Like SetValue it runs inside the game's update, so the file is saved later (OnGameFrame in
// quest.h).
uint32_t GetValue(void*, uint32_t i) {
    switch (i) {
    case 0: return opt_always_see_monster ? 1 : 0;
    case 1: return opt_always_show_map ? 1 : 0;
    case 2: return opt_monster_icon ? 1 : 0;
    case 3: return opt_question_mark_until_met ? 2 : opt_silhouette_until_met ? 1 : 0;
    case 4: return (uint32_t)(opt_icon_size < 8 ? 0 : opt_icon_size > 96 ? 88 : opt_icon_size - 8);
    case 5: return (uint32_t)(opt_outline_percent < 1 ? 0 : opt_outline_percent > 100 ? 99 : opt_outline_percent - 1);
    case 6: return opt_collectables ? 1 : 0;
    case 7: return opt_collect_hide_used ? 1 : 0;
    case 8: return opt_capture_skull ? 1 : 0;
    default: return 0;
    }
}

void SetValue(void*, uint32_t i, uint32_t v) {
    switch (i) {
    case 0: opt_always_see_monster = v != 0; break;
    case 1: opt_always_show_map = v != 0; break;
    case 2: opt_monster_icon = v != 0; break;
    case 3:
        opt_silhouette_until_met = v == 1;
        opt_question_mark_until_met = v == 2;
        break;
    case 4: opt_icon_size = (int)v + 8; break;
    case 5: opt_outline_percent = (int)v + 1; break;
    case 6: opt_collectables = v != 0; break;
    case 7: opt_collect_hide_used = v != 0; break;
    case 8: opt_capture_skull = v != 0; break;
    default: return;
    }
    g_settings_changed = true;
    g_settings_changed_frame = g_frame;
}

const char* const kHelpPages[] = {
    "Always see monster / Always visible map\r\nare the two map cheats.\r\nMonster icon draws the monster's "
    "own\r\nicon on its map marker.",
    "Before met: Full icon always, a black\r\nSilhouette, or a ? icon until the\r\nmonster has been met.\r\nSettings "
    "are saved to mapassist.ini.",
};

const char* HelpTitle(void*, uint32_t) { return "About Map Assist"; }
const char* HelpPage(void*, uint32_t, uint32_t i) { return i < 2 ? kHelpPages[i] : nullptr; }

const PurpleLibOptions kOptions = {
    sizeof(PurpleLibOptions), nullptr, Title, 9, DescribeRow, GetValue, SetValue, nullptr, nullptr, nullptr};
const PurpleLibHelp kHelp = {sizeof(PurpleLibHelp), nullptr, 0, 2, HelpTitle, HelpPage, nullptr};

// Called once by Purple-lib, and only during this call will it take a page.
void Register(const PurpleLibApi* api) {
    if (!api || api->version < 3) {
        LogWarn("Purple-lib API %u is too old: no Mod Options page", api ? api->version : 0u);
        return;
    }
    bool ok = api->add_options(&kOptions) && api->add_set_help(&kOptions, &kHelp);
    forge_log(ok ? 1 : 3,
              ok ? "[MapAssist] Purple-lib: Mod Options page registered (API %u)"
                 : "[MapAssist] Purple-lib refused the Mod Options page (API %u)",
              api->version);
}
} // namespace mod_options_page

} // namespace
