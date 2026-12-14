# Enhancement options — `upstream-dev`

Single source of truth for every enhancement the game ships: `docs/options.json`.
Each entry declares the id, settings key, default, maturity, what it interacts
with, rollback, whether it changes the picture and where it appears in the menu.
Enhancements with no settings key (the upstream v36.5 merge's presets, cheats,
save slots, chat, open rooms, screenshots, ROM hacks) are declared in the same
model's `features`, each anchored to the code it names. The tables below, the
README's experimental list, the bug report's `display.txt` and the golden corpus
are checked against that declaration by `tools/options_model.py`; an option
that exists in code but not in the model is a failing check, not a comment.

Regenerate the table with `make options` (it also re-runs the check). An
option that exists in the code but not in the model fails `make test`.

Two options moved from the cycle-2 M2 bookkeeping list to full entries:
`player_count` and `research_mode` (the merge's telemetry pair, on the model
now that the relay decisions are recorded — `docs/RELEASE.md`).

## Maturity levels

- **experimental** — opt-in, off by default, labelled in the README and the
  menu. It may change or be removed between versions.
- **beta** — on by default where it makes sense, known gaps documented,
  rollback tested.
- **stable** — on by default, golden-checked, no known conflicts.

## Options

<!-- options:begin (generated from docs/options.json by tools/options_model.py) -->

| id | settings key | default | maturity | interacts with | in bug report | rollback |
|---|---|---|---|---|---|---|
| `mode` | `mode` | `classic` | stable | — | yes | set to classic |
| `render_scale` | `render_scale` | `auto` | stable | `mode`, `outlines`, `soft_shadows`, `smooth_shading` | yes | set to 1 |
| `smooth_textures` | `smooth_textures` | `0` | stable | `mode`, `render_scale`, `texture_packs` | yes | set to 0 |
| `outlines` | `outlines` | `thin` | stable | `mode`, `render_scale` | yes | set to ds |
| `soft_shadows` | `soft_shadows` | `0` | beta | `mode`, `render_scale` | yes | set to 0 |
| `smooth_shading` | `smooth_shading` | `0` | beta | `mode`, `render_scale` | yes | set to 0 |
| `hd_text` | `hd_text` | `0` | beta | `mode`, `hd_text_shadows` | yes | set to 0 |
| `hd_text_shadows` | `hd_text_shadows` | `0` | experimental | `hd_text` | yes | set to 0 |
| `texture_packs` | `texture_packs` | `0` | beta | `mode`, `smooth_textures`, `upscale_textures` | yes | set to 0 |
| `music_packs` | `music_packs` | `0` | beta | `music_pack_volume`, `music_song_names` | no | set to 0 |
| `music_song_names` | `music_song_names` | `0` | stable | `music_packs` | no | set to 0 |
| `transmog` | `transmog` | `0` | beta | — | yes | set to 0 |
| `dslite_filter` | `dslite_filter` | `0` | stable | `lcd_colors`, `pixel_grid`, `motion_blur`, `backlight` | yes | set to 0 |
| `lcd_colors` | `lcd_colors` | `0` | stable | `dslite_filter` | yes | set to 0 |
| `pixel_grid` | `pixel_grid` | `0` | stable | `dslite_filter`, `window_scale` | yes | set to 0 |
| `motion_blur` | `motion_blur` | `0` | experimental | `dslite_filter` | yes | set to 0 |
| `backlight` | `backlight` | `max` | stable | `dslite_filter` | yes | set to max |
| `screen_gap` | `screen_gap` | `0` | stable | `layout`, `console` | yes | set to 0 |
| `console` | `console` | `0` | stable | `console_color`, `screen_gap` | yes | set to 0 |
| `console_color` | `console_color` | `dslite_black.png` | stable | `console` | yes | set to dslite_black.png |
| `integer_scaling` | `integer_scaling` | `0` | stable | `window_scale`, `actual_size` | yes | set to 0 |
| `actual_size` | `actual_size` | `0` | stable | `monitor_width_mm`, `integer_scaling` | yes | set to 0 |
| `monitor_width_mm` | `monitor_width_mm` | `0` | stable | `actual_size` | yes | set to 0 (automatic) |
| `window_scale` | `window_scale` | `2` | stable | `integer_scaling`, `pixel_grid`, `actual_size` | yes | set to 2 |
| `layout` | `layout` | `stacked` | stable | `mode`, `single_screen`, `widescreen_popout`, `widescreen_battle_hud`, `small_screen_corner`, `small_screen_size`, `small_screen_opacity` | yes | set to stacked |
| `single_screen` | `single_screen` | `0` | stable | `layout` | yes | set to 0 |
| `small_screen_corner` | `small_screen_corner` | `0` | stable | `layout` | yes | set to 0 |
| `small_screen_size` | `small_screen_size` | `1` | stable | `layout` | yes | set to 1 |
| `small_screen_hidden` | `small_screen_hidden` | `0` | stable | `layout`, `single_screen` | yes | set to 0 |
| `small_screen_opacity` | `small_screen_opacity` | `50` | stable | `layout` | yes | set to 50 |
| `swap_screens` | `swap_screens` | `0` | stable | `layout` | yes | set to 0 |
| `widescreen_popout` | `widescreen_popout` | `0` | beta | `layout` | yes | set to 0 |
| `widescreen_battle_hud` | `widescreen_battle_hud` | `0` | experimental | `layout` | yes | set to 0 |
| `second_window` | `second_window` | `0,0,0,0` | stable | `layout` | yes | set to 0,0,0,0 |
| `second_window_fullscreen` | `second_window_fullscreen` | `0` | stable | `second_window` | yes | set to 0 |
| `fullscreen` | `fullscreen` | `0` | stable | `window_scale`, `integer_scaling` | yes | set to 0 |
| `walk_any_direction` | `walk_any_direction` | `0` | stable | — | no | set to 0 |
| `upscale_textures` | `upscale_textures` | `0` | experimental | `texture_packs`, `mode` | yes | set to 0 |
| `music_pack_volume` | `music_pack_volume` | `100` | stable | `music_packs` | no | set to 100 |
| `discord` | `discord` | `0` | beta | — | no | set to 0 |
| `player_count` | `player_count` | `1` | beta | — | no | set to 0 (Help > Count me in the daily player count) |
| `research_mode` | `research_mode` | `0` | beta | — | no | set to 0 (Help > Research mode) |
| `downloadable_content` | `downloadable_content` | `0` | stable | — | no | set to 0 |
| `skip_intros` | `skip_intros` | `0` | experimental | — | yes | set to 0: the wrap writes nothing and the boot shows the logos and the opening movie as on the DS |
| `skip_text` | `skip_text` | `0` | experimental | — | yes | set to 0: the wrap reads and writes nothing and the text prints as on the DS |
| `gathering_spots` | `gathering_spots` | `0` | experimental | — | no | set to 0: the wrap only passes through and a Continue empties the spots that still have items, as on the DS |
| `canvass_grace` | `canvass_grace` | `0` | experimental | — | no | set to 0: the wrap only passes through and the link ends as soon as the game sees all sent |
| `journal` | `journal` | `0` | experimental | — | no | set to 0: the Journal item leaves the Game menu; nothing else changes, for the Journal only ever read (the save and the cartridge were never touched) |
| `safe_saves` | `safe_saves` | `0` | experimental | `save_slots` | no | set to 0: the write path is yesterday's again, byte for byte (the option off is the old fopen/fwrite path, unchanged); the copies already made stay in save-backups for Import |
| `zoom_indoors` | `zoom_indoors` | `0` | experimental | — | no | set to 0: the wrap only passes through and a roof still blocks Zoom and the chimaera wing, as on the DS |
| `billboard_quads` | `billboard_quads` | `0` | experimental | — | yes | set to 0: the wraps only pass through and the upright sprites stand slanted, as on the DS |
| `camera_zoom` | `camera_zoom` | `0` | experimental | — | yes | set to 0: the wraps only pass through and the camera sits exactly where the game puts it, as on the DS |
| `fps60` | `fps60` | `0` | experimental | — | yes | set to 0: the wraps only pass through and the game draws every second VBlank, as on the DS |
| `battle_hud_exact` | `battle_hud_exact` | `0` | experimental | `layout`, `widescreen_battle_hud` | yes | set to 0: the HUD keeps finding the panels in the composed picture, as before |
| `ui_size` | `ui_size` | `0` | experimental | `mode`, `render_scale`, `layout`, `hd_text` | yes | set to 0: the windows scale with the window, the DS's own behaviour |
| `language_hot_switch` | `language_hot_switch` | `0` | experimental | — | yes | set to 0: the language applies at the next start, as before |
| `enemy_info` | `enemy_info` | `1` | beta | — | yes | set to 0 (Mods > Enemy info in battles) |
| `battle_log` | `battle_log` | `0` | beta | — | yes | set to 0 (Mods > Battle log) |
| `battle_overlay` | `battle_overlay` | `0` | beta | — | yes | set to 0 (Cheats > Battle overlay) |
| `fullscreen_exclusive` | `fullscreen_exclusive` | `0` | beta | — | yes | set to 0 (borderless, the default); 1 is the old exclusive fullscreen (Windows) |
| `snapshot_slot` | `snapshot_slot` | `1` | beta | — | no | set to 1 |
| `snapshot_auto` | `snapshot_auto` | `0` | beta | — | no | set to 0 (Game > Automatic snapshot every 5 minutes) |

<!-- options:end -->

## Features (no settings key)

Not every enhancement is a `settings.ini` key. The features the upstream
v36.5 merge brought are declared in the same model (`docs/options.json`,
`features`) with the same fields — default, maturity, interactions,
rollback, whether it changes the picture — and each is anchored to the code it
names: its menu label must be in `runtime/menu_items.c`, its menu-item ids
must be defined in `runtime/menu.h` / `runtime/cheats.h`, and the files it
names must exist. An entry without its code, or an unanchored entry, fails
`make test`.

Their maturity is assessed against the same ladder at the merge; none is
experimental, and each names its known gap instead of being promoted on hope
(the cycle-2 M3 rule). `changes the picture` for a feature means through what
it sets or sends — a preset through the options it sets (each of those is kept
in a bug report's `display.txt`; there is no preset key to keep), cheats
through the input stream (bit 30 of the input word, `runtime/mod_cheats.c`:
a replay of the inputs replays the cheats, so a report needs nothing kept).

<!-- features:begin (generated from docs/options.json by tools/options_model.py) -->

| feature | default | maturity | interacts with | changes the picture | rollback |
|---|---|---|---|---|---|
| `presets` | none chosen (the settings' own defaults; a new install starts in the Dynamic Widescreen preset) | beta | `mode`, `render_scale`, `dslite_filter`, `layout`, `widescreen_popout`, `single_screen`, `swap_screens`, `console`, `console_color` | yes | choose another preset, or change any option by hand - a hand change unticks the preset; nothing is a switch, no clashing mix can be left behind |
| `cheats` | off (game/cheats/on.txt is the switch; the Cheats menu writes it) | beta | — | yes | Cheats > Turn off every cheat (game/cheats/on.txt emptied; a guest returns to their own cheats when the session ends) |
| `save_slots` | slot 1 (the usual dqix.sav; slots 2-10 are dqix-slot<N>.sav of their own) | beta | — | no | pick slot 1 again (Save slots); switching writes the current save first and copies nothing into another slot |
| `chat` | off (a folded tab; open it while playing together or in the lobby) | beta | `open_rooms` | no | fold the tab away (Chat: fold away / show); messages are never saved anywhere |
| `open_rooms` | off (the host chooses Open to anyone; the room is listed until the session starts) | beta | `chat` | no | host without Open to anyone (the room leaves the list when the session starts or hosting stops) |
| `screenshots` | not a switch (F12 / Game > Save screenshot writes screenshots/dqix-<date-time>.png) | beta | — | no | nothing to undo (do not press F12; old PNGs stay in the screenshots folder) |
| `rom_hacks` | the game's own ROM (the build refuses a different game: more than 0.5% of the symbol map's direct calls mismatched stops the build; a hack's few rewritten calls are allowed and listed) | beta | — | yes | build again from the unmodified ROM (the hack is the player's own file; nothing of it enters the repository) |
| `battle_multipliers` | off (Cheats > All cheats and codes, the multiplier-* entries; 100 percent = the game's own number) | experimental | `rom_hacks` | no | switch the multiplier cheat off (the live-cheat list keeps it off at the next start; upstream's own exp-x*/gold-x* code mods are separate files and untouched) |

<!-- features:end -->

## Maturity contract

Each level has written entry and exit criteria in `docs/options.json`
(`maturity_levels`). Promotion is a one-line edit of `default` + `maturity`
there, with the README list and `docs/OPTIONS.md` regenerated in the same PR.
A regression demotes the option in the same PR that records it in
`MILESTONES.md`.

| level | entry (summary) | exit (summary) |
|---|---|---|
| experimental | declared with default 0, in the README list and the menu, rollback recorded, kept in bug reports | effect recorded on a GL machine, no out-of-scope CRC drift, one clean nightly cycle, a stable default story |
| beta | promoted from experimental with its exit criteria met, gaps written down | a golden case or matrix cell exercises it, no matrix conflict, cost recorded |
| stable | promoted from beta, covered by the corpus, rollback from `settings.ini` alone | a regression demotes it to beta and is recorded |

Known gap for every post-composition option: the automated environment has no
display or OpenGL, so the *visual* half of the exit bar (window screenshots)
is run by hand on a GL machine. That is why no experimental option was promoted
in cycle 1 — promoting on no evidence would empty the word "beta".

### Cycle 1 decisions (experimental features)

Each experimental option stays **opt-in, off by default and labelled**; none is
promoted without the evidence its exit criteria name. The decisions and their
exit criteria live in `docs/options.json` (`experimental_decisions`):

| option | decision | what promotion needs |
|---|---|---|
| `hd_text_shadows` | keep opt-in | GL capture of the HD-text corpus cases, identical CRCs, one clean nightly cycle |
| `motion_blur` | keep opt-in | before/after window captures, frame-time cost in `docs/PERF.md`, no CRC drift |
| `upscale_textures` | keep opt-in | a corpus run with a small bundled pack, GL capture, no crash/leak over a session |
| `widescreen_battle_hud` | keep opt-in | wide-layout battle window captures with/without the HUD, false-positive audit, identical CRCs |
| `layout = wide_dynamic` | keep the value experimental | window captures of a field, a menu and a battle; no CRC drift against wide; one clean nightly cycle |

## Interaction matrix

Conflicts are either fixed or documented as unsupported. Unresolved cells are
marked `?` and block M3 exit. No cell is unresolved as of cycle 2; each
`supported` cell names the code path that defines the behaviour, which is what
the golden corpus asserts (the assertable cells are in `tests/golden/corpus.json`
-> `matrix`; a cell that needs a second game instance — cheats x a session — is
covered by the named code path, which the session discipline of
`runtime/mod_cheats.c` defines).

| combo | result | status |
|---|---|---|
| Classic × any enhanced option | enhanced options ignored | supported |
| Enhanced × widescreen (wide) | 3D renders in 16:9 | supported |
| Enhanced × Dynamic Widescreen | scene-aware widescreen | supported |
| Enhanced × HD text | letters redrawn at full res | supported |
| Enhanced × DS Lite filter | filter applied to final image | supported |
| Enhanced × mods (texture) | PNGs replace game textures | supported |
| Enhanced × mods (music) | OGG/FLAC replaces game songs | supported |
| Classic × mods (texture) | mods disabled (Classic only) | supported |
| Classic × widescreen | widescreen disabled | supported |
| widescreen × single_screen | widescreen wins: `single_screen` is ignored (it only applies to the stacked, side-by-side and corner layouts) and U / the left trigger hides the small screen instead, i.e. `small_screen_hidden` (`MI_SINGLE` ticks and toggles that one in widescreen) | supported (`frontend_sdl.c`: `single = g_single && !wide` in `canvas_layout_for`; `menu_check(MI_SINGLE, wide ? g_small_hide : g_single)`; switching to a wide layout clears `g_single`) |
| hd_text × hd_text_shadows | shadows on HD letters | supported |
| dslite_filter × lcd_colors | color correction | supported |
| cheats × a session (multiplayer) | supported: cheats travel in each player's input stream (bit 30, `runtime/mod_cheats.c` `session_pack`), so every PC of the session carries them out on the same frame — each player's cheats work on their own console; a guest can take the host's cheats while the session runs (the host's hidden console writes them to a shared block, `mod_hostcheats_*`) and returns to their own after it; cheats that only count at startup stay off in a session on every PC alike (`cheats_session_reset` on session start/end); the quick cheats (`runtime/cheats.c`, USA) are off while playing together | supported |
| presets × single_screen | supported: choosing any preset clears `single_screen` with every other layout switch (`preset_apply` sets `g_single = 0`), so no clashing mix is left behind; changing `single_screen` by hand afterwards unticks the preset (`preset_current` no longer matches) (`runtime/frontend_sdl.c`) | supported |
| chat × open_rooms | supported: in an open room (`session_public()`) the chat hides rude words (`runtime/chat.c` `filter_words`), any player can be muted by name (a click on it) and the host can remove a player (`kick_player`, `MI_SES_KICK` / `!kick` in the chat); messages are never saved anywhere, in any room (`runtime/chat.c`) | supported |
| journal × the game's language | supported: the Journal's item, quest and recipe names are read from the cartridge in the language the game is set to (Language in the Game menu, `g_fw_language`); a language the USA game lacks falls back to its English files (`runtime/journal.c` `lang_code`, the same rule `runtime/transmog_items.c` uses); without a cartridge the pages fall back to numbers, still readable | supported |
| safe_saves × save_slots | supported: with safer saves on, every write of a save file — the save chip's flush (`runtime/card.c` `backup_flush`), a slot copy or an import (`runtime/frontend_sdl.c` `write_save_file`) — goes through the one atomic write (`runtime/safe_save.c`), and the automatic copies of the file in use rotate in `save-backups` (the newest ten; the player's own copies are never rotated away); emptying a slot still moves its save to `save-backups` by hand, as before | supported |
| battle_hud_exact × layout (widescreen) | supported: the exact read is the wide layouts' battle HUD data source — `hud_update` (`runtime/frontend_sdl.c`) prefers the game's own panel records (`runtime/second_screen.c`, `battle_hud_exact`) to its picture analysis while they are valid, and falls back to the analysis for any frame they are not (a bad pointer fails closed); the HUD's pieces and their placement stay the layouts' own (the M6 arbitration: DQ9Recompiled's second-screen overlay's layout half is this fork's own, older) | supported |
| battle_hud_exact × ui_size | supported: independent surfaces — the panel records feed the battle HUD's pieces, the UI size the 3D message windows' own scale; neither reads the other's state, and with both on each does its own work in its own pass | supported |
| ui_size × hd_text | supported, by construction: the M6 arbitration — HD text redraws the 2D windows' letters at the composed size, so `ui_size` deliberately scales no 2D layer (the letters would be left misplaced); the 3D message window's glyphs are the game's own textures, drawn by the 3D engine, and scale with the window, and the scale never goes below 1 divided by the Enhanced resolution, so the letters stay sharp | supported |
| ui_size × Classic | supported: ignored — the resolution gate holds the scale at 1 in Classic, and the wraps send nothing to the GX FIFO at all (the corpus case `ui_size_closed` asserts the identity) | supported |
| language_hot_switch × the game's language (the Journal) | supported: the Journal's item, quest and recipe names are read from the cartridge in the language the game is set to (`g_fw_language`); the hot switch changes the same setting the language menu always did, so the Journal follows it exactly as after a restart (`runtime/journal.c` `lang_code`, the same rule `runtime/transmog_items.c` uses) | supported |

## Replay completeness

A bug report must reproduce what the player saw, so every option that changes
the picture is copied into the report's `display.txt`
(`report_display`'s `KEEP` list in `runtime/frontend_sdl.c`). Widescreen and
Dynamic Widescreen are both `layout` values and are kept, together with the
widescreen small-screen geometry, the battle HUD, HD text and its shadows, the
DS Lite filter and its parts, scaling, the console shell and the mod switches.
`tools/options_model.py` fails if an option marked `affects_picture` is missing
from that list.

What the report cannot carry is the player's own content: a texture or music
pack's files, `transmog.ini`, a custom `fonts/` pair. `display.txt` records the
switches that were on; the folder is expected to be attached with the packs it
uses. Personal and network settings (name, MAC, server) stay out of it on
purpose. Cheats need nothing kept: they ride the input stream, so the input
replay carries them (`runtime/mod_cheats.c`).

## Defaults migration (for players updating from v34 and earlier)

Upstream v35.1 and v35.2 changed the defaults; the v36.5-carrying release
applies them to existing players through a one-time migration in
`settings_load` (`runtime/frontend_sdl.c`):

- **Dynamic Widescreen, once.** A settings file written before v35.1 (no
  `settings_version` line — every release of this fork up to v34.0.1 writes
  such a file) starts over in the Dynamic Widescreen preset on the first
  start after the update: Enhanced, 4x, Dynamic Widescreen, no matter which
  layout it had, and the DS Lite screen filter off. It happens once, with a
  notice in the window's title explaining what moved; `settings_version` is
  saved from then on and nothing is changed again.
- **DS Lite filter off.** v35.2 stops the DS Lite screen filter on a new
  install (a new install starts with no filter, whatever the mode), and turns
  it off once for settings saved by v35.1 that still had it on in a widescreen
  layout. Players from this fork's v33/v34.0.1 releases reach the same state
  through the v35.1 move above (the preset itself sets the filter off).
- **Rollback.** Everything the migration changed is an ordinary option again:
  pick any preset, or change any option by hand (F5 the mode, F2 the layout,
  F6 the filter); a hand change unticks the preset, and no clashing mix can be
  left behind. A player who wants exactly their old setup back sets it by
  hand once — the migration never runs a second time.

The corpus asserts the migration: case `v351_migration` (a pre-v35.1 settings
file) must be pixel-identical to case `preset_dynamic` (the preset's explicit
settings) — `tests/golden/corpus.json`, "presets x v35.1 default migration".

## Notes

- `mode` is the root toggle: Classic = DS's own 3D renderer (pixel-exact),
  Enhanced = 3D on the GPU at 1-4x.
- Options with maturity `experimental` must be labelled as such in the README
  and are opt-in; `README.md` has an **Experimental options** list for exactly
  the rows marked `experimental` here (`hd_text_shadows`, `motion_blur`,
  `upscale_textures`, `widescreen_battle_hud`). The `wide_dynamic` value of
  `layout` (Dynamic Widescreen) is also experimental and is labelled
  `(Experimental)` inline in the README and the in-game menu. Adding or
  promoting an experimental option means editing that list in the same PR; the
  conformance check fails until it is done.
- Three rows act **after** the DS screens are composed and therefore cannot
  show up in the golden corpus' frame CRC (`tests/golden/corpus.json`): `dslite_filter` ×
  `lcd_colors` (fragment shader), `hd_text` × `hd_text_shadows` (the GL letter
  pass) and widescreen × `single_screen` (which screen the window shows). Those
  cells are asserted `crc_equal_postprocess`: identity is the requirement there
  — the option must not change the emulated picture — and their own effect is
  checked with `DQIX_GL_DUMP` on a GL-capable machine or a window screenshot.
  See `tests/golden/README.md`, "What the CRC covers".
- Every new enhancement must enter `docs/options.json` in the same PR that adds
  it; `make test` runs the model check before anything else.
