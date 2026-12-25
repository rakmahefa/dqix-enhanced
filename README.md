# DQIX Enhanced

[![Join the Discord](https://img.shields.io/badge/dynamic/json?url=https%3A%2F%2Fdiscord.com%2Fapi%2Fv10%2Finvites%2FCczgRv36NK%3Fwith_counts%3Dtrue&query=%24.approximate_member_count&label=Discord&suffix=%20members&logo=discord&logoColor=white&color=5865F2&style=for-the-badge)](https://discord.gg/CczgRv36NK)

**Dragon Quest IX: Sentinels of the Starry Skies, as a native PC game.**

DQIX Enhanced turns your own Dragon Quest IX ROM (USA or European cartridge dump) into a native PC game. The game's code is recompiled to run directly on your computer, with the DS hardware reimplemented around it. It is not an emulator: it preserves the original game's behaviour while adding the features below.

No game code, graphics, music, or ROM is included. You must provide your own legally dumped ROM.

This is a fork of [sackchief's dqix-enhanced](https://github.com/sackchief/dqix-enhanced) with its own release channel, focused on the Linux launcher, Android build, and the fork's enhancements. Development happens on `main` or on feature branches cut from it.

Join the community on [Discord](https://discord.gg/CczgRv36NK) for help, news, and friends to play with.

## Why DQIX Enhanced

- **Native recompilation** of the original game, not an emulator.
- **Classic and Enhanced modes**: pixel-exact DS output or a sharp GPU-rendered 3D scene.
- **Dynamic Widescreen**: the map stays out of the way while the game's windows and battle panels move clear of it.
- **Online play**: tag mode and co-op with up to 4 friends, plus chat and open rooms.
- **The online world restored**: DQVC, downloadable quests, and special guests, even offline.
- **Mods, cheats, and quality-of-life options**: transmog, save slots, journal, safer saves, and more.

## Screenshots

![DQIX Enhanced main menu in Enhanced mode with Dynamic Widescreen](docs/images/enhanced-6.jpg)

The main menu in Enhanced mode with Dynamic Widescreen: the DS's two screens become one wide view, with the game's own windows kept clear of the map.

## Download

Releases are published on the [DQIX Enhanced releases page](https://github.com/rakmahefa/dqix-enhanced/releases). Choose the download for your platform:

| Platform | Download | What it is |
|---|---|---|
| **Linux** (x86_64 or ARM64) | `DQIX-Enhanced-<version>-Linux-<arch>.tar.gz` **and** `DQIX-Enhanced-<version>-source.tar.gz`, with their `SHA256SUMS` files | The launcher with its SDL2 payload, plus the source snapshot that builds the game |
| **Android** (arm64) | `DQIX-Enhanced-<version>-Android-arm64.zip` | One download containing the launcher APK, its payload, and the source |
| **Windows** 10 or 11 (64-bit) | `DQIX-Enhanced-<version>-Windows-x64.zip` | The project source, built on your PC by `Install Dragon Quest IX.bat` |
| **macOS** | Source snapshot | Build from source; experimental |

Only the two Linux files together form the Linux launcher artifact. The product archive carries the launcher and SDL2 runtime; the source archive (identical on every architecture, downloaded once) carries the build materials. The Android ZIP is the complete Android product in one file. The Windows and macOS downloads are source snapshots that build the game on your machine. None of them contain the game or a ROM.

### Linux (x86_64 and ARM64)

1. Download both Linux files from the [releases page](https://github.com/rakmahefa/dqix-enhanced/releases), matching your architecture and using the same version.
2. Extract both into the same folder. They share the `DQIX-Enhanced` directory and merge into one workspace.
3. Run `./DQIX-Enhanced/dqix-launcher` and follow the five steps: choose your ROM, check the tools, select a workspace, build, and play.

Python 3, PyYAML, a C compiler, GNU Make, and OpenGL development headers are required. The launcher's Tools page can install them on supported Debian/Ubuntu, Fedora, and Arch-family distributions. Build output is written to `log.txt` in the workspace root, with a **Copy log** button in the launcher. Your workspace, ROM copy, game, log, and saves stay on your computer.

### Windows (10/11 64-bit)

1. Download `DQIX-Enhanced-<version>-Windows-x64.zip` from the [releases page](https://github.com/rakmahefa/dqix-enhanced/releases) and unzip it.
2. Double-click **`Install Dragon Quest IX.bat`**. The setup window asks for your ROM (`.nds`, or a ZIP containing it), where to install the game (Documents by default), and which desktop/Start-menu shortcuts to create. It then installs the free build tools (MSYS2) and builds the game; the first build takes 10–20 minutes. Press **Play now** at the end.
3. Start the game later from the desktop or Start menu. It is listed in Windows Settings > Apps and can be uninstalled there; your saves are kept unless you choose otherwise.

To build without the setup window, put your ROM in the `rom` folder and double-click **`BUILD.bat`**. The game appears in `game\dqix.exe`.

If MSYS2 is already installed in an unusual location, put its folder (for example `D:\tools\msys64`) in `msys2-path.txt` next to `BUILD.bat`. An old MSYS2 installation is updated or repaired; if that is not possible, the installer asks before installing a fresh copy and keeps the old one renamed.

Your saves (`dqix.sav`) and settings (`settings.ini`) live in the `game` folder. **Do not share the `game` or `build` folders**: they contain the game.

### Android (arm64)

Download `DQIX-Enhanced-<version>-Android-arm64.zip` from the [releases page](https://github.com/rakmahefa/dqix-enhanced/releases), install the APK, open **DQIX Enhanced**, choose your ROM and workspace folder, then select **Prepare the game folder** and **Play**. The template runs through the runtime interpreter on the phone. For the full-speed recompiled game, build the payload from your ROM on your PC with `make android` and install your own APK; see [android/README.md](android/README.md) for the complete flow.

### macOS (experimental)

Download the source snapshot from the [releases page](https://github.com/rakmahefa/dqix-enhanced/releases) or clone the repository and build from source. There is no packaged macOS launcher yet.

## Features

### Core game

- **Classic mode**: every frame matches a real DS pixel for pixel, checked against a reference emulator, with the original sound and timing.
- **The full adventure**: story, alchemy, grottoes, Quester's Rest, downloadable quests, and special guests.
- **Original save format**: saves remain compatible with DS save editors and tools.

### Graphics and display

- **Enhanced mode**: renders the 3D scene on your GPU at up to 12x the DS resolution, or Auto for your monitor, with optional smooth textures and HD text. Press F5 to switch between Classic and Enhanced at any time.
- **DS Lite look** (on first launch): a screen filter with DS Lite colours, pixel grid, backlight levels, optional motion blur (experimental), and DS Lite frame artwork in six colours, including actual-size display. F6 toggles the screen filter, F7 the console frame.
- **Presets**: Dynamic Widescreen (default on new installs), Basic Widescreen, and Classic Mode. Every individual option can still be changed by hand.
- **Dynamic Widescreen**: the map stays in the top-left corner while the game's own windows and battle panels move clear of it.
- **Flexible display**: any window size, fullscreen, stacked or side-by-side screens, sharp pixel scaling, single-screen mode, screen swap (F9), and a second window for multi-monitor play. In widescreen the map can also live in its own window.
- **Camera zoom**, **UI size**, **60 FPS**, and other display enhancements are listed under Experimental options below.

### Gameplay and quality of life

- **Controllers and remapping**: keyboard, mouse (as the touch screen), and gamepads, with every key and button configurable in Game > Controls.
- **Convenience**: fast forward (Tab), reset without closing the game (Ctrl+R), volume controls, and the game's own icon generated from your ROM.
- **Walk in any direction** (on by default): the left stick steers like the stylus instead of the D-pad's eight directions.
- **Transmog** (Mods menu): create and share up to 10 outfits in `mods/transmog`; appearance changes only.
- **Save slots** (Game > Save file): up to ten independent adventures, with copy and import from emulator saves.
- **Journal** (experimental): quests, party, alchemy, inventory, and adventure statistics read from the current save.
- **Safer saves** (experimental): atomic writes and rolling backups in `save-backups`, including in-game rollback.

### Mods, cheats, and records

- **Cheats menu**: hundreds of cheats and Action Replay codes for USA and European ROMs, validated against your own ROM at build time. Includes *All cheats and codes*, *Battle cheats*, battle overlay (by mogelpeter), and quick USA cheats (by Duwang2).
- **Battle multipliers** (experimental): scale damage, experience, gold, and drop chances through the live-cheat lists.
- **Battle HUD from the game's records** (experimental): exact widescreen HUD positions without image analysis.

### Online and downloadable content

- **Tag mode and co-op** with up to 4 players online, using the host's address and automatic UPnP where available.
- **DQVC shop**: the original 52 weekly sales on their original calendar, plus daily stock per player.
- **Downloadable quests**: delivered through Sellma from a server built into the game, with no internet connection required; an option can unlock all quests and special guests at once.

### Experimental options

The **Experimental options** below are off by default and may change or be removed between versions. They are the first to break with new work. Full details, settings keys, and rollback rules are in [docs/OPTIONS.md](docs/OPTIONS.md).

- `hd_text_shadows` — HD text shadows and outlines.
- `motion_blur` — DS Lite screen ghosting.
- `upscale_textures` — xBR upscaling of 3D textures.
- `widescreen_battle_hud` — widescreen battle HUD over the 3D scene.
- `layout = wide_dynamic` — Dynamic Widescreen layout value; the field stays fixed and windows move around the map.
- `skip_intros` — skip logos and the opening movie on boot.
- `skip_text` — hold B to finish the current message instantly.
- `gathering_spots` — a Continue no longer empties gathering spots that still hold items.
- `canvass_grace` — tag-mode guest cards always arrive whole.
- `zoom_indoors` — Zoom and the chimaera wing work under a roof too.
- `billboard_quads` — upright sprites face the camera instead of staying slanted.
- `journal` — read-only quest, party, alchemy, and inventory journal.
- `safe_saves` — atomic saves, rolling backups, and in-game rollback.
- `battle_multipliers` — scale damage, experience, gold, and drop chances.
- `camera_zoom` — pull the camera back with the mouse wheel and right stick.
- `fps60` — draw on every VBlank instead of every second one.
- `battle_hud_exact` — read battle HUD panels from the game's own records.
- `ui_size` — fixed-size 3D message windows at 2x, 3x, or 4x scale.
- `language_hot_switch` — switch the game language without restarting.

## Controls

| DS | Keyboard | Gamepad |
|---|---|---|
| D-pad | Arrow keys | D-pad / left stick |
| A / B / X / Y | X / Z / S / A | Face buttons by position (right / bottom / top / left) |
| L / R (camera) | Q / W | Shoulder buttons, or right stick while walking |
| START / SELECT | Enter / Right Shift | Start / Back |
| Touch screen | Left mouse button on the bottom screen | |

All keys and buttons can be remapped in **Game > Controls**. Useful shortcuts:

- **Tab** — fast forward on/off
- **P** — pause
- **Ctrl+R** — reset
- **- / =** — volume
- **F5** — Classic / Enhanced mode
- **F2** — layout
- **U** — single screen
- **F9** — swap screens
- **K / I / O** — widescreen small-screen corner, size, and opacity
- **F11** — fullscreen; double-click outside the touch screen to leave it
- **F12** — screenshot to the `screenshots` folder
- **F10** — bug report

With a controller, the triggers control single screen and swap; stick clicks control the small-screen corner and opacity; hold **Start + Select + L + R** to reset.

## Playing with friends

Everyone needs the same version of the game.

1. Save your adventure first: the game restarts for a session.
2. One player hosts through **Wireless > Play with friends far away > Host**. A window shows the address to send to friends, with a Copy button.
3. The other players choose **Join a friend** and paste that address.
4. When everyone is in the host's list, the host presses **Start the game**.

Then play as you would with DS systems side by side: canvass for guests with Erinn, or visit and invite through Pavo.

Joining with a code uses this fork's own relay. Upstream's relay serves only upstream's builds, not this fork's versions. If joining with a code fails, the fork's relay may not be online yet: join with the host's direct address instead.

If friends cannot connect, the host's router may not have opened the port automatically. Either forward TCP port 27900 to the host's PC, or have everyone join a virtual LAN (Tailscale, ZeroTier, or Radmin VPN) and use the host's address there.

**Chat**: while playing together (and in the lobby), a chat tab sits at the bottom left. Open it to see players' names and messages, click the bottom line to type, and press Enter (or the arrow beside it) to send. The top arrow folds it back into the tab, which shows the number of new messages. Click a player's name to mute them. With a controller: *Wireless > Play with friends far away > Chat*. Messages are never saved and never appear in bug reports or screenshots.

**Open rooms**: to play with anyone, choose *Open to anyone* when hosting and write a short note (for example, "grotto farming" or "story, chapter 5"). The room is listed under *Wireless > Play with friends far away > Browse open rooms* until the session starts, and anyone on the same version can join. In open rooms the chat filters rude words, the host can remove a player (*Remove a player*), and your save is copied to the `backups` folder before you play with people you do not know.

Looking for other players? Use *Wireless > Play with friends far away > Find people to play with*, the *Join the Discord* button while hosting, or the community [Discord](https://discord.gg/CczgRv36NK).

## Privacy

### Player count

When the game starts, it reports to this fork's relay that it is being played. It sends only:

- the version (for example `v36.2`);
- the system (`Windows`, `Linux`, `Steam Deck`, or `Mac`) and game region (USA or Europe);
- whether research mode is on;
- a random number assigned by the relay, so each game is counted once. The relay replaces it once it is a day old and deletes numbers unused for 24 hours.

No names, saves, or information about your PC are sent or kept. The count requires the fork's relay; while it is offline, nothing is sent. The count is on by default. To disable it, use **Help > Count me in the daily player count** or set `player_count = 0` in `settings.ini`.

### Research mode

DQIX Enhanced plays the whole game, but much of Dragon Quest IX's code is still being studied. Research mode helps the project understand how the game behaves by recording sessions for replay.

The game asks once whether to enable research mode. When enabled, it sends a session recording when you close the game. A recording contains:

- your button presses;
- the save you started from and ended with, with character and guest names replaced;
- settings needed to replay the session (such as language and mode, never your name);
- the list of game functions that ran, and which map you were on and when you were in a battle, frame by frame.

No screenshots, personal files, or other information from your PC are sent. Recordings are anonymous and cannot be traced back to you or deleted individually. Short sessions, sessions with cheats enabled, and sessions with friends are not recorded. Recordings that cannot be sent yet wait in the `research` folder and are sent the next time the game starts. Change the setting any time under **Help > Research mode**; **Help > About research mode** explains it again.

## Updating and troubleshooting

The game checks for a new release when it starts and asks before changing anything. **Help > Check for updates** downloads the new version, rebuilds the game from your ROM, and restarts. Your saves and settings are kept, and the previous version remains in the `update` folder (`update\rollback.bat` restores it).

If you are updating from v34 or older, your settings move once to the Dynamic Widescreen preset (Enhanced 4x, DS Lite filter off) on the first start, with a note in the window title. You can change everything back by hand; the migration never runs again. Details are in [docs/OPTIONS.md](docs/OPTIONS.md).

If something goes wrong, press **F10** in the game. It saves a report in `game\reports\` with a box for describing what happened. For multiplayer issues, also include `game\session\front.log`.

**Windows Defender reports the game as a virus?** The game is built on your own PC, so your `dqix.exe` is new to Microsoft and unsigned. Defender is especially wary of programs that go online (multiplayer, the player count, research mode). This is normally a false positive, often reported as `Trojan:Win32/Bearfoos.A!ml` (the `!ml` suffix means a guess, not a known virus). Add the game's folder as an exclusion in Windows Security > Virus & threat protection > Manage settings > Exclusions > Add an exclusion > Folder. If Defender removed the executable, restore it from Protection history or rebuild the game. If you can, share the detection name from Protection history (for example `Trojan:Win32/...`) on Discord.

Questions or stuck? Ask on the [Discord](https://discord.gg/CczgRv36NK).

## Development

Development happens directly on `main` or on feature branches cut from it. There is no upstream-sync branch.

Quality is enforced by the repository:

- `make test` runs the recompiler semantics, packaging and policy tests, options model, ownership map, and the ICM contract/link check (`tools/check_context.py`).
- `make golden` / `make golden-check` verify Classic mode pixel identity.
- `make release` builds the deterministic launcher and payload archives.

Entry points for contributors and agents:

- [AGENTS.md](AGENTS.md) — where things live and which contract to read for each task
- [CONTEXT.md](CONTEXT.md) — the build and validation pipeline: inputs, commands, outputs, checks
- [docs/CONTEXT.md](docs/CONTEXT.md) — which document answers which question: release artifacts, options, ports, maps, ownership, review, performance, credits, Android, and the changelog

Each working folder (`runtime/`, `recomp/`, `tools/`, `tests/`, `docs/`, `android/`) has its own `CONTEXT.md`; everything else is routed from the pages above.

## Credits and license

This fork builds on [sackchief's dqix-enhanced](https://github.com/sackchief/dqix-enhanced), the original DQIX recompilation project. Function names and boundaries come from the public-domain [Dragon Quest IX decompilation project](https://github.com/DQIX/dqix-decomp). The wireless chip, 3D renderer, and sound follow research from the melonDS emulator.

Full credits, decompilation details, and third-party notices are in [docs/CREDITS.md](docs/CREDITS.md).

Dragon Quest IX is © Square Enix / Level-5 / Armor Project / Bird Studio / Koichi Sugiyama. This project is not affiliated with or endorsed by Square Enix or Nintendo. It contains no game files and only works with a ROM dumped from your own cartridge.

License: GPL-3.0-or-later (see [LICENSE](LICENSE)).
