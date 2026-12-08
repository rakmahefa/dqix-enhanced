# PORTS — the DQ9Recompiled feature map

What this fork ports from `birabittoh/DQ9Recompiled` (MIT) into its own
mechanisms (`wrap.txt` / `hle.txt` / `patches.txt` and the C runtime), in
what order, and what is deliberately not ported. The plan lives in
[MILESTONES.md](MILESTONES.md) (M1–M6 the waves, M7 Android, M8 CI); this
file is the map every wave works from: each feature classified once, with
its sites and cost, so a wave never re-researches what M1 settled.

How to read it. **Source**: the file(s) there (`src/hooks/`). **Sites**:
the hook sites (module + address, as declared in their
`config/hooks/*.toml`); the addresses are EU (YDQP) and USA (YDQE) alike
unless the site is in main above 0x0200F3B8 — the 16 bytes the European
ROM inserts (see "The address discipline" below). **Mechanism**: how it
lands here — `wrap` (a `wrap.txt` entry, `runtime/<feature>.c`),
`patch` (a `patches.txt` word), or `runner` (this fork's own loop, no
game site). **Cost**: S (a few sites, one option), M (a handful, or one
subsystem), L (a subsystem, or runner work). Every port ships off by
default with the six marks (docs/options.json), fail-closed on unverified
addresses (the GPC2 rule, docs/REVIEW.md).

## Shipped

| Feature | Source | Sites | Mechanism | Wave | Cost | Evidence |
|---|---|---|---|---|---|---|
| Skip intros | `skip_intros.cpp` + `dq9_arm9.toml`, `dq9_arm9_ov020.toml` | ov020 0218BF38 (logos' compare), main 02000FD8 (movie's compare) — both region-stable | `wrap`: ov020 0218b710 (the boot sequence) — the phase byte ctx+0x7F6C at entry, the movie byte ctx+0x7F72 at exit | M1 | S | `runtime/skip_intros.c`, wrap.txt's fork block, `tests/skip_intros`, corpus `skip_intros_closed` |

## The waves

### M2 — Convenience (7 ports, ~15 sites)

| Feature | Source | Sites | Mechanism | Cost |
|---|---|---|---|---|
| Skip text | `text_instant.cpp` | main 02065D14 (chars per frame), 02044168 (the advance key) | wrap the message manager's step; a huge speed prints to the next stop | S |
| Quit to title | `quit_to_title.cpp` | ov003 0215B1DC (the power-off screen), main 0201232C (the pad update) | wrap the scene; a press on the screen becomes a console reset | S |
| Recent commands (last used first) | `recent_commands.cpp` | ov000 0217B02C / 0217B15C / 0217B228 (the three lists), 0217B608 / 0217B7E0 / 0217BA68 (the chooses); main 020AA92C / 020AB118 / 020AB4D4 (the save/load) | wrap the lists and the save block | M |
| Profile page | `profile_page.cpp` | ov008 02189BE0 | wrap the slow-link member profile | S |
| Sound catchup | `sound_catchup.cpp` | arm7 037FF760 (the SndThread) | wrap the ARM7 catch-up branch | S |
| Gathering spots | `gathering_spots.cpp` | main 0208EA6C (the field start) | wrap the field start; skip the emptying call after a Continue | S |
| Canvass exchange | `canvass_exchange.cpp` | ov003 02171840, 02171C98 (host/child exchange) | wrap the two "all sent" waits | S |

### M3 — Data and battle (7 ports, ~45 sites)

| Feature | Source | Sites | Mechanism | Cost |
|---|---|---|---|---|
| Unlimited quests | `quest_limit.cpp` | main 02096164, 02062CB4, 0209522C, 020961D4, 020617F0, 02096318, 0209646C, 020AA928, 020AB104, 020AB4C0; ov002/ov003 02157540; ov023 021F3234 / 021F3380 / 021F34D4 / 021F360C; ov024 021DF770 | wrap the slot base (their port moves the slots to free ITCM past 8); save compatibility is the risk — the save copies mgr[0, 0xA0) | L |
| Inn guests (live models) | `inn_guests.cpp` | main 0203D038, 0203D2F8, 0203D30C, 0203D390, 020409A0, 020409B0, 020B49CC, 020B67C8, 02040C3C, 020CA064, 020C9BF0; ov017 0218F0C0 (the build heap) | wrap the spawner; each guest built in its own heap in title RAM | L |
| Grotto draw (whole floors) | `grotto_draw.cpp` | main 020169B4, 02016B1C, 02016B34, 02016BD0, 02016BE4, 02016C88, 02016C9C | wrap the tile loops' bounds | M |
| Battle multipliers | `battle_multipliers.cpp` | ov000 0215CE84 (the snapshot); ov023 021EE4F4 (EXP), 021F51EC (gold), 021F4A00 / 021F4AC8 (drops), 021F47E0 (boss items); ov024 021EC7AC (damage) | wrap the scale sites; **one entry point shared with the cheats mailbox** (the arbitration) | M |
| Battle targets (top screen) | `battle_targets.cpp` | ov000 0217B3B4, 0217B3C8 | wrap the target slot and choose | S |
| Zoom indoors | `zoom_indoors.cpp` | ov002 02165CDC (the Zoom-kind compare) | make the compare see 2 (warp) for 1 (under a roof) | S |
| Billboard quads | `billboard_quads.cpp` | main 020B5404 (the BBY node), 020B4BFC (the shape) | mark the node, straighten the quad before it is sent | S |

### M4 — Camera and movement (3 ports, ~8 sites)

| Feature | Source | Sites | Mechanism | Cost |
|---|---|---|---|---|
| Camera zoom (distance) | `camera_zoom.cpp` | main 0202E4F8 (the view), 0202E138 (the projection's near plane), 02052208 (the fog), 02051B78 / 02051D64 (fixed-fog maps) | wrap the camera apply; everything derived from the camera sees the moved one | M |
| Camera rotation (unlocked) | `camera_rotation.cpp` | main 020A2364, 020A23C8 (the yaw clamps) | skip the clamp after each step | S |
| Analog movement | `analog_movement.cpp` | main 020383F0 (the D-pad's angle) | swap the code's angle for the stick's, past the path snap | S |

The camera hooks' on-screen buttons (their `Dq9TouchStopsEmote` at main
02053AA4) defer to M7's input layer, as the strike record below holds.

### M5 — Speed (2 ports)

| Feature | Source | Sites | Mechanism | Cost |
|---|---|---|---|---|
| Fast forward (x2/x3/x4) | `fast_forward.cpp` | runner-side (no game site) | this fork's own frame loop — closes the carried M4.3 backlog row | M |
| 60 FPS (Fast/Accurate) | `frame_rate.cpp` | main 020439DC, 02043C2C (the 2D window's halves), 020173F8 / 0203F6F8 / 0207EA14 (the box-test waits); ov000 02160A10 (battle slow motion); ov017 0218C78C (the VBlank wait) | the work-halving sites port as wraps; their native-lookup parts (01FF88C4, 020425F4, 0204E1D8, 020CA440, 020B6ADC — the heap, kerning, blit, GXFIFO, geometry buffer) are **already native in this fork's recomp output**, so the port costs less than upstream's | M |

### M6 — Display and language (3 ports + the strike record final)

| Feature | Source | Sites | Mechanism | Cost |
|---|---|---|---|---|
| 2nd-screen overlay | `screen_layouts.cpp` | main 020D86E0 (G3_SwapBuffers, shared with UI size) + runner-side | **arbitrated against Dynamic Widescreen** — the arbitration is part of the port | L |
| Text box size / UI size | `text_box_size.cpp` | main 02044514 / 02044530 / 02044534 / 0204453C (the window draw), 0205C984 / 0205CB5C (the choice window), 020D86E0 (the 2D layers), the stylus arrow 02096C50..02096F48 and the dead zones 02038324 / 02096A1C / 02096D80; ov017 0219B088, 0219ACB0, the world icons (4 begin/end pairs) | **arbitrated against HD text**; the widest site set of the plan | L |
| Language hot-switch (+ JP) | `language.cpp`, `ja_font.cpp`, `ja_convert.cpp` | main 020C99F8 (the firmware read), 020E5124 / 02000E2C (the session tables), 020D86E4 / 02079910 / 02032554 (the field reloads), ov002 02155C34 (the camp menu), ov023 021F68DC / 021FA670 / 021F7AD0 (the title); the JP fonts: main 02042988, 020424F4 / 0204255C, 02067CE4, 0206BDE8, ov003 0215F41C / 0215F4FC / 0215EC90 | the JP half only on a JP-carrying cartridge (their own rule) | L |

### M7 — Android (a platform, not a hook port)

The payload built for Android (aarch64 NDK, the SDL2 frontend), a Gradle
launcher APK (their `android/` as the MIT reference, attribution kept),
the Enhanced 3D and HD text validated on an Android GPU, touch through
the existing input layer — where the deferred input features (mouse
menus' touch logic, the touch buttons, the virtual stylus) are decided.

## Struck: already covered here (not ported)

| Feature | There | Here | Reason (2026-12-08, M1) |
|---|---|---|---|
| Heap leak fix | ov034 022A2868 | `patches.txt` ov034 022a2878 (the same allocation NOPed) | ours predates the port plan; one fix, not two |
| DQVC / Wi-Fi / local DLC | `wfc_downloads.cpp`, `dqvc_schedule.h` | `wfc/`, `runtime/wfc.c`, the relay | the fork's own restored online world; porting theirs would replace, not add |
| Netplay (relay, host) | `netplay_host.cpp`, recomp-net | `runtime/hosting.c`, `relay.c`, join codes | same: the fork's own |
| Game chat | `game_chat.cpp` (ov012 / ov017 sites) | `runtime/chat.c` | rides the fork's own session net |
| Discord presence | `discord_presence.cpp` | `runtime/discord.c` | already there |
| Any resolution / scaling | their renderer | Enhanced mode (12x 3D, HD text) | already there, differently |
| In-game Options row | `camp_options.cpp` + ov004 (9 sites) | the launcher's own menu, `docs/options.json` | the fork's options model is the product; their row reuses the game's own WFC row, ours does not |
| Save row (import/export) | ov004 `Dq9SaveRow*` | Save slots / Roll back (M4) | already there |
| Local wireless (LAN) | `local_wireless_diag.cpp`, arm7 027E8AD0 / 027EB384 | the session net | the fork's own net stack serves it; their diagnostics sites stay theirs |

## Out of scope (dated reasons)

| Feature | Reason (2026-12-08, M1) |
|---|---|
| Mouse-friendly menus | hover needs a pointer over the window — the Android milestone (M7) takes the input work instead; re-decided at M6 close |
| Touch buttons / virtual stylus | same: M7's input layer absorbs them |
| Netplay relay (coturn) | the fork keeps its own relay (docs/RELEASE.md) |

## The address discipline (M1's proof)

DQ9Recompiled's sites are EU (YDQP) addresses; this fork is USA-first and
`tools/region.py` moves main-module addresses for the European ROM (its
`EUR_SHIFTS`: +8 from 0x0200F3B8, +0x10 from 0x0200FB20; the overlays,
ITCM, DTCM and the data never move). A port's addresses are therefore
written USA-first in `wrap.txt` / `patches.txt`, and `region.py` carries
them to the European build. A site below 0x0200F3B8 in main, or anywhere
in an overlay or the data, is the same address in both regions — skip
intros' two sites are of that kind, proven from the shift table. Anything
in main between 0x0200F3B8 and 0x020EEBE0 moves +8/+0x10 (the first
port to need that is M5's 020439DC: +0x10). No address is trusted on
paper alone at ship time: unverified sites fail closed (off by default,
the REVIEW.md row, the GPC2 rule).

## The cost measured (M1's number)

One port of cost class S = 1 wrap entry + one `runtime/<feature>.c`
(~100 lines) + the option's six marks + 1 harness + 2 packaging tests.
Skip intros, measured by `tests/skip_intros`: the wrap runs **once per
boot** — on 5.05 ns, off 1.74 ns per call (one read and two writes at
most); per-frame cost is zero, for the wrap sits on the boot sequence,
not in any frame's path. The whole-feature cost against the corpus: the
on-case `skip_intros_closed` asserts the post-boot frames stay
byte-identical. CI seconds: the plan-open Checks run was #27; the M1
close run is recorded in MILESTONES.md's evidence log — the harness adds
under one second to the suite.
