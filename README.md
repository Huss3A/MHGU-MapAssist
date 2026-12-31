# Map Assist

Shows more on the quest map of *Monster Hunter Generations Ultimate* **1.4.0**. A plugin for the
[MHGURecomp](https://github.com/morerokk/MHGURecomp) PC port, built for [Forge](https://github.com/Fexty12573/forge).

- **Always see monster**: monsters are always marked, without paint or skills.
- **Always visible map**: the map is shown from the start.
- **Monster icons**: a marker shows the monster's own icon. Until you have met it, it can be a black silhouette or a "?".
- **Capture skull**: a skull fades in and out on the icon when the monster can be captured.
- **Collectables**: gathering, mining, bug and fishing spots with the game's own item icons. Used-up spots turn grey or disappear.

It also knows the monsters added by MHGU Definitive Edition, and draws the icons of installed texture packs.

## What you need
- MHGU with update **1.4.0**
- the MHGURecomp PC port. Switch emulators with Forge 2.0.0 or newer: this version has not been tested there
- [KatLib](https://github.com/Huss3A/MHGU-KatLib/releases). 1.2.0 or newer is recommended: without it the icons are the mod's own decoded copies
- optional: Purple-lib, for a page with the main settings in the game's own Options window

## Install
1. Install KatLib.
2. Download `MapAssist-<version>.zip` from the [Releases page](https://github.com/Huss3A/MHGU-MapAssist/releases).
3. Put the `MapAssist` folder from it into the game's mods folder.

## Settings
In the Forge menu (**Insert** on the PC port) under **Map Assist**. With Purple-lib also under Options > Mod Options.

They are kept in `mapassist.ini` in the save data. A few can only be set there:

| Key | What it does |
|---|---|
| `ui_anchor_aspect` | Where the HUD sits on a wide screen. Leave it at 0 (automatic) |
| `picture_aspect` | The port's AspectRatio in hundredths, if the picture has black bars |
| `offset_x`, `offset_y` | Moves the monster icons. Lost when a setting is changed in the menu |
| `marker_ids` | More animation ids that are monster markers |
| `debug_link` | 1 = a detailed log |

`mapassist_icons.ini` in the save data can give a monster another icon, one per line: `85 = 70` (monster number = icon number), or `1_02 = 1` for variant 2 of monster 1.

## Known limits
- With Definitive Edition, the game's own silhouette can flicker under the icon at the start of a quest.
- A marker whose monster is not certain shows a "?" instead of a guess.

**Reporting a problem:** send the lines with `[MapAssist]` from the log.

## Build
Needs [devkitARM](https://devkitpro.org/wiki/Getting_Started) and Python 3. Everything else is in this repository.

```
make DEVKITPRO=C:/devkitPro        # build/mapassist.nro
```
On Windows `.\build.ps1` does the same from PowerShell. Check that the `build id` line is not all zeros, then put the
plugin at `MapAssist/romfs/nativeNX/plugins/mapassist.nro`, with `manifest.json` in `MapAssist`.

## How it works
- **Marked monsters, visible map:** the game asks two questions ("is this monster marked?", "is the map shown?"). The plugin answers yes, but only to the code that draws the map.
- **Monster icons:** the game's marker is shrunk until it can't be seen, and the icon is drawn in its place. The game's own marker list says which monster it is. If that has no answer, the movement of marker and monster is compared.
- **Capture skull:** the game's own test for capturing is called.
- **Collectables:** the spots are read from the game's list, and the game's own functions turn them into places on the map.

Nothing about monsters, items or capture limits is stored in the plugin, except which icon belongs to which monster.

## The source
One program, split into headers that `src/mapassist.cpp` includes in order.

| File | What |
|---|---|
| `mapassist.cpp` | Start-up: installs the hooks, registers with KatLib |
| `forge_api.h`, `katlib.h`, `purplelib.h` | The functions of Forge, KatLib and Purple-lib |
| `runtime.h`, `game_memory.h`, `text.h`, `save_files.h`, `plugin_state.h` | Helpers: safe memory access, text, files |
| `options.h`, `settings_file.h`, `settings_menu.h`, `mod_options_page.h` | Settings: values, ini file, Forge menu, Options page |
| `quest.h` | What is done every frame of a quest, capture test |
| `monsters.h`, `monster_tiles.h` | Finds the monsters; which icon each one has |
| `map_state.h`, `map_layouts.h` | Which map is being drawn |
| `marker_sprites.h`, `marker_entries.h`, `marker_matching.h`, `marker_hooks.h` | Finds the markers and the monster each belongs to |
| `hud_target_icon.h`, `marker_icon_choice.h`, `marker_positions.h` | The target's icon in the HUD, which icon a marker gets and where |
| `collectables.h` | The gathering spots |
| `map_overlay.h` | Draws icons, skull and spots |
| `game_textures.h`, `monster_sheets.h`, `item_icons.h`, `texel_blocks.h` | The game's icon textures, and decoding them |
| `game_archive.h`, `inflate.h`, `gui_layout_file.h` | Reads files inside the game's `.arc` archives |
| `crt0.s`, `../plugin.ld`, `../tools/elf2nro32.py` | Turn the build into a `.nro` |

## Credits and license
Copyright (c) 2026 Huss3A. [CC BY-NC 4.0](LICENSE): use, change and share it, give credit to Huss3A, don't sell it.
Parts by others keep their own licences:
- `plugin.ld` and `src/crt0.s`: Fexty's Forge ([MIT](LICENSE-Forge-MIT.txt)).
- `src/inflate.h`: an altered version of Mark Adler's puff ([zlib](LICENSE-puff-zlib.txt)).
- `src/monster_sheets.h` and `src/map_overlay.h`: partly based on MHGURecomp ([MIT](LICENSE-MHGURecomp-MIT.txt)).
- `src/purplelib.h`: Purple-lib by PurplefinNeptuna ([MIT](LICENSE-Purple-lib-MIT.txt)).
- `third_party/cimgui`: [cimgui](https://github.com/cimgui/cimgui) and [Dear ImGui](https://github.com/ocornut/imgui) (MIT, licences in the folder).

The icon list for Definitive Edition's monsters was sent in by a user.

No game files are included. Not affiliated with Capcom.
