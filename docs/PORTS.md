# PORTS — the DQ9Recompiled feature map

What this fork ports from `birabittoh/DQ9Recompiled` (MIT) into its own
mechanisms (`wrap.txt` / `hle.txt` / `patches.txt` and the C runtime), in
what order, and what is deliberately not ported. The wave labels (M1–M6 the
port waves, M7 Android, M8 CI) are kept from the former milestone plan; this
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
| Skip text | `text_instant.cpp` | main 02065D14 (the speed register feeds the accumulator) | `wrap`: main 02065990 (the print step) — while B is held, the accumulator (mgr+0x80) gains 4096 characters; the manager found via the owner literal 020421BC→+28 | M2 | S | `runtime/skip_text.c`, `tests/convenience`, corpus `skip_text_closed` (their register is spent mid-function; the accumulator is the same feed — REVIEW.md carries the deviation) |
| Keep gathering spots | `gathering_spots.cpp` | main 0208EA5C (the call; EU 0208EA6C, +0x10) | `wrap`: main 0208ec04 (the emptying function itself — exactly one caller in the map) — skipped when on | M2 | S | `runtime/gathering_spots.c`, `tests/convenience`, corpus `gathering_spots_closed` |
| Tag-mode exchange grace | `canvass_exchange.cpp` | ov003 02171840 (host), 02171C98 (child) — the sites after the all-sent calls | `wrap`: main 0205e488 (the all-sent checker; EU +0x10), gated on the two return addresses — all-sent held for six calls, resetting on not-sent | M2 | S | `runtime/canvass_exchange.c`, `tests/convenience`, corpus `canvass_grace_closed` (their MP-frame half: the port's open item, REVIEW.md) |
| Battle multipliers | `battle_multipliers.cpp` | ov000 0215CE84 (the battle init); ov023 021EE4F4 (EXP), 021F51EC (gold), 021F4A00 / 021F4AC8 (drops), 021F47E0 (boss items); ov024 021EC7AC (damage) | `wrap`: the fork's own five seams — the damage chain's outermost (021e6a90, the executor's return 021EC7AC carrying the ids), the rewards function (021f5150, r2 the experience array), the gold share (021f44d0), and the RNG (main 02032370) and percentage roller (main 020742fc) gated on the drop function's call sites (021F4A08, 021F4AD0, 021F47EC — this fork's relocs) | M3 | M | `runtime/battle_mult.c`, `tests/datawave`, the `multiplier-*` live cheats (the M3 arbitration: one entry point, the cheats mailbox) |
| Zoom indoors | `zoom_indoors.cpp` | ov002 02165CDC (the Zoom-kind compare) | `wrap`: ov017 021acd30 (the flight starter), gated on the under-a-roof call's return address (02165FE8, this fork's relocs) — the ceiling flag cleared, which is the outdoor branch's own call | M3 | S | `runtime/zoom_indoors.c`, `tests/datawave`, corpus `zoom_indoors_closed` |
| Billboard quads | `billboard_quads.cpp` | main 020B5404 (the BBY node command), 020B4BFC (the shape command) — both command-table entries | `wrap`: the two SDK command functions (RenderCommand_8 at 020b53f4, RenderCommand_5 at 020b4bec — the USA shift lands exactly on their EU sites): the node marks, the shape straightens the one quad it draws, in place, before it is sent | M3 | S | `runtime/billboard_quads.c`, `tests/datawave`, corpus `billboard_quads_closed` |
| Camera zoom (distance) | `camera_zoom.cpp` | main 0202E4F8 (the view), 0202E138 (the projection's near plane), 02052208 (the fog), 02051B78 / 02051D64 (fixed-fog maps) — all five mid-function, EU | `wrap`: this fork's own three seams — the projection builder (020c28a0, its only caller the apply: r3 the near plane, r4 the camera, position +0x120 and target +0x12C final) dollies the camera's own position and moves the near plane out; the apply (0202e0a4) restores the camera's state after its copies; the fog helper (020c54a4, G3X_SetFog: r0 enable, r1 mode, r2 shift, r3 offset, r7 the block) reshapes the curve, gated on the per-frame caller (RecomputeAdvancedLighting 02051d28). The wheel and the right stick drive the distance | M4 | M | `runtime/camera_zoom.c`, `tests/camerawave`, corpus `camera_zoom_closed` |
| Fast forward speed | `fast_forward.cpp` | runner-side (no game site) — their queries shape their runner's turbo | this fork's own frame loop: the pacing waits out one period over the cap (x2/x3/x4) in 3D scenes only, the scene sampled once per VBlank on the guest's own thread by a wrap on the VBlank IRQ handler (02012bd8) — no limit (the default) is the old pacing exactly | M5 | S | `runtime/fast_forward.c`, `tests/speedwave`, corpus `ff_speed_closed` (the M4.3 "faster battles" row closes here: the cap holds through a battle's turns) |
| 60 FPS (Accurate) | `frame_rate.cpp` | ov17 0218C78C (the loop's VBlank wait bound), main 020439DC / 02043C2C (the 2D window's halves), ov000 02160A10 (the battle's slow motion), 01FF88C4 / 020425F4 / 0204E1D8 / 020CA440 / 020B6ADC / the three box-test waits (their native helpers) | `wrap`: the VBlank handler (02012bd8) counts the game's VBlank twice (ctx+0x3C8), so the loop's wait for the second one is gone and it draws 60 at its own speed — this fork's guest clock is frame-locked, so no overclock, card speedup or scheduler windows are needed, their whole runner half; the float-to-int (0200c5fc) answers the battle's slow motion at its one call (the return to ov000 02160A10, region-stable). Their native helpers are already native in this fork's recomp output (recompiled C, no interpreter); their 2D half-rate and Fast mode are struck below | M5 | M | `runtime/frame_rate.c`, `tests/speedwave`, corpus `fps60_closed` |
| Battle HUD: the game's own records | `screen_layouts.cpp` (the exact half: `ReadBattleHud`, `SampleScreenLayout`) | main 020D86E0 (G3_SwapBuffers — the sample point; this fork's 020d86d0, +0x10) + the panel manager in guest state (ctx 0x020F33D8 → +0x3718 → +1708 → ctrl+14176: the order at +108, four 1096-byte records at +2392 — the member +76, x/y +68/+72, the tall flag +36 — and seven 224-byte windows at +644) | `wrap`: G3_SwapBuffers (020d86d0), reading the records once per presented frame on the guest's own thread and publishing them double-buffered for the frontend's `hud_update`, which prefers them to its own picture analysis while they are valid — the layout half is not ported (this fork's own layouts already draw the second screen over the main one; the arbitration below) | M6 | S | `runtime/second_screen.c`, `tests/displaywave`, corpus `battle_hud_exact_closed` |
| UI size | `text_box_size.cpp` (the 3D half: `Dq9TextBoxBegin/End`, `Dq9ChoiceWindowBegin`) | main 02044514 / 02044534 / 02044530 / 0204453C (the bl 0x02066D00 call sites, mid-function), 0205C984 / 0205CB5C (inside the choice draw) — all mid-function call-site hooks; this fork wraps the callees instead: main 02066cf0 (their 02066D00, +0x10; two callers in this fork's map) and main 0205c96c (their 0205C97C; four callers — the message window's own choice-list thunk 02044530 and the standalone ov013/ov017/ov020 lists, their documented sites) | `wrap`: the two function entries — push the position matrix, multiply the centre-anchored scale (k = 192·n / the main screen's height in window points, never below 1/render_scale, never in Classic / outside the game proper) into it, call the window, pop: the game's own GX commands through the game's own FIFO; a nested choice list rides the outer's scale (their nested-pair rule); the touch maps back through the scale at this fork's own feed (frontend_sdl.c), the state published by the choice wrap | M6 | S | `runtime/text_box.c`, `tests/displaywave`, corpus `ui_size_closed` |
| Language: switch at once | `language.cpp` (the session half: `Dq9SessionTextLoad`, `Dq9LanguageReload(Field)`) | main 020C99F8 (OS_GetOwnerInfo's store, mid-function — not needed here: this fork owns the firmware, the boot code's mirror at 0x027FFCE4 is the write), 020E5124 (the session text loader — entry, wrappable; this fork's 020e5114, +0x10; one caller in this fork's map), 02000E2C / 020D86E4 (the loop-head and swap-instruction hijacks — their driver; this fork drives from the G3_SwapBuffers wrap instead, calling the loader by address the way the vanish mod calls the game's own code) | `wrap`: G3_SwapBuffers (020d86d0, chained under the exact read) gated on the field loop's swap call (the return 0218C7AC, region-stable — their own gate): the switch writes the firmware mirror's language bits (the game's own refresh before every text load carries it to the context), and the session tables (articles, standard strings) reload through the game's own loader, called via dispatch_call at the pass boundary — the same place their field driver runs it | M6 | M | `runtime/language.c`, `tests/displaywave`, corpus `language_hot_switch_closed` |

## The waves

### M2 — Convenience (3 shipped, 4 re-classed with dated reasons, 2026-12-08)

**Shipped** (the Shipped table above): skip text, keep gathering spots,
tag-mode exchange grace.

**Re-classed:**

| Feature | Was | Now | Reason (2026-12-08, the M2 record) |
|---|---|---|---|
| Quit to title | M2 | blocked on `machine_reset()` (an owner task) | a console reset needs the boot re-run (`boot_firmware` + the subsystem re-inits live in upstream files — `runtime/main.c`); the two wraps' design is recorded below |
| Recent commands (last used first) | M2 | M3 (the data wave) | the six sites' panel rides r7–r10 mid-function; the enclosing functions' arguments are not established in any source this tree holds, and the save block (main 020a9eb8 / 020aaf84) is M3's quest-limit dive anyway |
| Profile page | M2 | M3 | the site's "go on" value is not traceable from the maps (no reloc into ov008 for it; the candidate callee has two other callers in main) — needs the ROM dive M3 takes |
| Sound catchup | M2 | M5 (with fast forward, its parent) | it is fast forward's audio companion, and this fork's ARM7 recompiler has no wrap rail (hle only — `hle7.txt`); M5's runner-side speed work is where it can live |

**Quit to title's recorded design** (ships when `machine_reset()` does):
wrap `func_ov003_0215b1dc` (the power-off screen scene: note each frame
it is in step 3, scene+0x580) and `func_0201229c` (the pad update: a new
press or a new touch, 30 frames after the screen came up, asks the
runtime for the reset — frame counting, not wall clock, for replays).

### M3 — Data and battle (3 shipped, 6 re-classed with dated reasons, 2026-12-08)

**Shipped** (the Shipped table above): battle multipliers (the
arbitration port), zoom indoors, billboard quads.

**The arbitration record (the M3 bar).** Battle multipliers get one entry
point, shared with the existing cheats mailbox (`runtime/mod_cheats.c`):
the values live in the frame state the mailbox's switches set
(`g_mod_mult`, cleared every frame, set again by the `multiplier-*` live
cheats — `cheats/codes/multiplier-{exp,gold,damage-dealt,damage-taken,
drops}-{x2,x4}.txt`), so they also work while playing together: the values
travel in the session's input stream and every PC applies the same one
at the same frame — stronger than their host-message design, which this
fork's own net does not need (no battle-init snapshot: a mailbox switch
lands on every machine in the same frame by construction). The Cheats
menu's old "Experience x2..x8" row — the second, competing mechanism —
is retired into them: its `cheats.ini` key still loads (as the
single-player local default, `battle_mult_percent`'s rule), its wrap is
gone, its menu rows point at the live cheats. Upstream's own
`exp-x2/x4/x8` and `gold-x2/x4/x8` code mods (`cheats/codes`, upstream's
files, left untouched) still patch the multiply in the battle setup
itself; with one of those on, the two multiply on top of each other — the
pair is recorded in the model's `interacts_with` and the options model's
feature note. Upstream files are upstream's: the retirement touched only
this fork's own row.

**Re-classed (each with the blocker the wave's own dive found):**

| Feature | Was | Now | Reason (2026-12-08, the M3 dive) |
|---|---|---|---|
| Unlimited quests | M3 | blocked on the walker repoints (a ROM-dive owner task) | their port moves the slots to ITCM and repoints a register at nine mid-function sites (main 02062CB4, 0209522C, 02096164; ov002/ov003 02157540; ov023 x4; ov024 021DF770 — each inside a different walker in this fork's map); a wrap cannot reach a register computed mid-function, and an HLE rewrite of nine walkers is not a port but a reimplementation. The save-tail half needs the cartridge-save patch API besides. Unblock: the ROM's instruction encodings at the nine sites (a `patches.txt` study) or one HLE'd walker proven per walker |
| Inn guests | M3 | blocked on title RAM (a runner owner task) | their port maps 4 MB of host RAM at 0x08000000 (`nds_bus_map_title_ram`), builds each guest's character in its own frame heap there, and rides four mid-function spawner sites (main 0203D2F8/0203D30C/0203D390 inside func_0203d028, ov017 0218F0C0 inside func_ov017_0218f064) plus texture pages the renderer does not have. This fork has no title RAM and no 32 texture pages: the port is a runner extension first, then a hook port. Unblock: the title-RAM mapping decision (M7's Android work decides the memory map anyway) |
| Grotto draw | M3 | blocked on the bounds patch (a ROM-dive owner task) | all seven sites sit mid-body of one function (main 020169B4..02016C9C, all inside func_02016874, size 0x518): their hooks overwrite the tile loops' bounds registers after the function computes them — a wrap sees only the entry. Unblock: the ROM's bound-computation instructions (a `patches.txt` word-level study, fail-closed), or the fork's own tile-array draw from the runner side (a Classic-mode renderer change, not a port) |
| Battle targets | M3 | blocked on the pointer plumbing (an input-layer owner task) | the feature is a click on a monster on the top screen: it needs a top-screen pointer in the runner's input layer (this fork's mouse stops at the touchscreen and the in-game menu), and its two sites are mid-function of the target step (ov000 0217B3B4/0217B3C8 inside func_ov000_0217b380 — the widget's entry at +0x34, the A at +0x48); the wrap-around alternative needs the cmd object, whose pointer rides r10 mid-function. Unblock: M7's input layer (the same one the strike record's mouse-menus row defers to), then the seam re-dive |
| Recent commands | M3 (from M2) | blocked on the panel seam (a ROM-dive owner task) | the M2 re-class pushed it here for this wave's dive; the dive confirms the blocker: all six sites ride r7–r10 mid-function (func_ov000_0217ae90 +0x19c/+0x2cc/+0x398, func_ov000_0217b518 +0xf0, func_ov000_0217b6d0 +0x110, func_ov000_0217b8a4 +0x1c4), and the panels are records the ov000 menu fills per battle — no argument of any enclosing function carries one in any source this tree holds. Unblock: the ROM's argument setup at those six functions' entries |
| Profile page | M3 (from M2) | blocked on the page pointer (a ROM-dive owner task) | the M2 re-class pushed it here for the dive; the dive found the fork's own seam (the last load step func_ov008_0218aa24 is a function entry, wrappable) but the receive-flags byte the wrap must read rides the page in r10 at the caller's mid-function site (func_ov008_021895a8 +0x638), and the step's own arguments are not established in any source this tree holds. Unblock: the ROM's argument setup at func_ov008_0218aa24's entry |

### M4 — Camera and movement (1 shipped, 1 re-classed with its blocker, 1 struck as already covered, 2026-12-08)

**Shipped** (the Shipped table above): camera zoom (distance) — the wave's
M-class port, three wraps where their five hooks sit mid-function (the
arbitration of this wave's dive: all five of their sites are
mid-function, so the fork found its own seams in its own map — the
projection builder's sole caller is the apply, the fog helper's
per-frame caller is the lighting recompute).

**The deviations from their port, recorded (docs/REVIEW.md):** the dolly
lands on the camera object before the apply's own adds, so the shake
keeps its own amplitude instead of scaling with the distance; the fog
reads the distance from this frame's wrap state, not the published
camera; their Auto mode (follow the window size) is not ported — this
fork's widescreen layouts own the window question; and maps with fixed
fog (their mid-function branch redirect 0x02051D64 → 0x02052208, EU, is
not a wrap's to take) keep the map's own fog — zoomed out, the fog is
thicker there, the exact trade-off their comment names. The on-screen
camera buttons and the right-stick-as-L/R half of their runner controls
defer to M7's input layer as the strike record holds; this fork's input
layer already presses L and R from the right stick (runtime/input.c's
stick_camera), which is the half that works without one.

**Re-classed:**

| Feature | Was | Now | Reason (2026-12-08, the M4 dive) |
|---|---|---|---|
| Camera rotation (unlocked) | M4 | blocked on the clamp branches (a ROM-dive owner task) | their unlock is two mid-function compares (main 020A2364/020A23C8 EU, `cmp r6, r1` with r1 the band edge 0xC91): true jumps past the clamp to the call that sets the yaw (0202E6A8 USA, `mov r0, r10; bl` — their own jump target names it). A wrap cannot take that branch: the setter is only called when the clamp passes, and the clamp runs before the position is computed, so no wrap-side seam exists — a post-step yaw write is re-clamped by the next step. Unblock: the ROM's instruction encodings at the two sites (a patches.txt word study, fail-closed on the ROM verification), or the setter-call seam once the call's arguments are established from the ROM |

**Struck: already covered here (not ported):**

| Feature | There | Here | Reason (2026-12-08, M4) |
|---|---|---|---|
| Analog movement | `analog_movement.cpp`: the left stick walks at any angle, past the path snap — itself a mid-function branch jump (main 020383F0 EU, on_true jumps to the walk) | `walk_any_direction` (stable, runtime/input.c's stick_walk): the left stick does the DS's own any-angle walk — a stylus drag at the field's middle, through the game's own follow, "to the game (and to friends in a session) it is just the stylus" — session-safe by construction, with the stylus arrow already hidden while it walks (tags.txt) | the fork's own mechanism is older, shipped and stable; the port would be a second, weaker mechanism for the same outcome (theirs rides guest state the input stream does not carry) |

### M5 — Speed (2 shipped, 2 struck with dated reasons, 2026-12-08)

**Shipped** (the Shipped table above): fast forward speed (the cap in 3D
scenes — and with it the carried M4.3 "faster battles" row closes: a cap
of x2/x3/x4 holds through a battle's turns, the slow enemy turn
animations run at the cap, the menus around them uncapped) and the 60 FPS
mode, Accurate — re-implemented against this fork's own frame loop, not
ndsrecomp's, which answered most of their port by itself: their runner is
cycle-based, so a pass that fits in one VBlank needs the ARM9 overclocked
to 2x, the cartridge 16x and longer scheduler event windows; this fork's
guest clock is frame-locked (`runtime/io.c`: `time_cycles` derives from the
frame and the line), so a pass per VBlank is 16.7 ms of the game's own
time by construction and the game, which times itself from the pass,
runs at its own speed at 60 just as it did at 30 and at 20 — their whole
runner half is not this fork's to port. What remains is the guest's own
wait, and that the fork's wraps CAN take: their bound change
(ov17 0218C78C, the 2 becomes 1) is mid-function, but the count it rests
on (ctx+0x3C8, the VBlanks since the last pass) is the game's own VBlank
handler's — the wrap counts it twice and the loop's arithmetic lands
exactly where theirs does. The battle's slow motion (their part at ov000
02160A10, right after the float-to-int call) reaches the fork as a wrap
on the float-to-int itself, gated on that one return address (an overlay
address, both regions alike).

**Struck: deliberately not ported (dated reasons):**

| Feature | Reason (2026-12-08, the M5 dive) |
|---|---|
| 60 FPS, Fast (their gpu3d_interp: the halfway image on each free frame) | their renderer's interpolation between the last and the in-progress 3D image — a change to this fork's gpu3d.c / gl_render.c (upstream files), a renderer feature, not a port; this fork's Enhanced mode answers smoothness by resolution instead. Re-decided at M6's display wave, where the renderers are arbitrated |
| Sound catchup (from M2, with fast forward) | already covered by construction: their ARM7 sound driver ticks on a real-time timer while their runner fast-forwards the ARM9, so the driver falls behind and their hook adds ticks; this fork runs the ARM7 in lockstep with every guest frame, so at any fast-forward speed the driver advances with the game by itself, and the audio output is discarded while fast — the fork's standing choice (DQ9R's extra ticks would answer a runner problem this fork does not have) |
| The 2D message window's half-rate (their parts 2-3, main 020439DC / 02043C2C) | both sit on mid-function branches no wrap can take (the same blocker class as the camera clamps): at 60 the window is redrawn on every pass while its text prints, about twice the original's work per second — their measurement was ~2 ms a frame on an i7, carried by the host; the option's note records it. Unblock: the ROM's instruction encodings at the two sites (a patches.txt word study, fail-closed), or the upload-skip wrap once the block's call sites are verified from the ROM |

Their native helpers (the heap lookup, the kerning scan, the 4bpp
blitter, the GXFIFO send, the geometry command buffer, the box-test
waits) were struck at plan-open, and the dive confirms: they are already
native in this fork's recomp output — recompiled C loops with the fork's
own bus, no interpreter and no per-instruction dispatch; their "run the
guest loop natively" hooks answer ndsrecomp's own overhead, which this
fork never had.

### M6 — Display and language (3 shipped, the strike record final, 2026-12-09)

**Shipped** (the Shipped table above): the exact battle-HUD read (the
2nd-screen overlay's data half), UI size (the 3D message windows at a
fixed size), the language hot-switch (the session half).

**The arbitration record (the wave's question: do the display ports add
to the Enhanced mode instead of forking it?).**

- *2nd-screen overlay, against Dynamic Widescreen.* Their port draws
  the second screen over the main one — the map in the field from a
  corner, see-through, the battle's commands cut into panels — and this
  fork already has every one of those pieces in its own layouts:
  Basic Widescreen's small screen (K/I/O: the corner, the size, the
  opacity), the battle HUD's pieces over the 3D, the stacked layouts
  the title and the movies keep (widescreen.txt's scene rules), the
  see-through fill with the near-white frames solid (gl_render.c's
  piece mask). Their layout half is therefore not ported — it would be
  a second, weaker mechanism for outcomes this fork shipped years ago.
  What their port has that this fork lacks is the exact data: the
  battle's own panel records, read from guest state at the sample
  point, where this fork's `hud_update` found the panels by their
  colours in the composed picture — heuristics that flicker across a
  fade (their own port's motivation: their page tests match a battle's
  effects for a frame, "which flipped the layout back and forth") and
  guess at a party of one. The port is that read, published at the
  swap, preferred by the HUD while valid; the picture analysis stays
  the fallback, and every frame a bad pointer fails closed.
- *Text box size, against HD text.* Their port scales both the 3D
  message windows and the 2D windows (the presenter scaling the BG
  layers about the centre). The 2D half is deliberately not ported:
  this fork's HD text redraws the 2D windows' letters at the composed
  size (runtime/text_hd.c's GL letter pass), so scaling those layers
  would leave the HD letters misplaced — and this fork's widescreen
  layouts already answer "more of the scene around the windows" their
  own way, the game's windows moving right, clear of the map (the same
  window-question record the camera wave's deviation made: the layouts
  own it). Their Auto (follow the window) is struck for the same
  reason. The 3D half ships on this fork's own seams — their call-site
  hooks are this fork's wrap entries (the two callees are function
  entries in this fork's map), the push/scale/pop are the game's own GX
  commands through the game's own FIFO, and the sharpness floor (never
  below 1 / the Enhanced resolution, so a glyph's texels still cover a
  raster pixel each) is the arbitration against the renderer and HD
  text: the letters stay sharp at any fixed size. A shrunk 3D choice
  list maps the touch back through the scale at this fork's own feed —
  their Dq9InteractPromptTouch rule — so a tap lands where the entry is
  drawn.
- *Language, on the fork's own firmware.* Their port overrides the
  firmware language read mid-function inside OS_GetOwnerInfo; this fork
  builds the firmware itself (io7.c), so the boot code's own mirror of
  the user settings (0x027FFCE4) is the fork's to write — and the game's
  own refresh before every text file load (0x0200fb08, 58 callers in
  this fork's map) carries the new language to everything that loads
  after the switch, no hook needed. The session tables (the one text
  set loaded once per session) reload through the game's own loader,
  called by address from the swap wrap at a pass boundary — the vanish
  mod's `dispatch_call` pattern, the first port to use it — where their
  driver hijacks loop instructions this fork's wraps cannot reach.

**Re-classed (the blockers the wave's own dive found, each with its
unblock):**

| Feature | Was | Now | Reason (2026-12-09, the M6 dive) |
|---|---|---|---|
| The camp menu's text | M6 | blocked on the camp object (a ROM-dive owner task) | their hook learns the camp menu object at ov002 0x02155C34, mid-function inside the step at 0x02155C18, r5 = the object; a wrap sees neither the pointer (it rides no argument at the step's entry) nor the state-0 write their port drives with it. Until then the camp menu keeps its old language until the next field load — their own fallback behaviour, their own log line for it. Unblock: the camp object's owner pointer from the ROM (the ov002 map's argument setup at the step's entry) |
| The spell and ability names | M6 | the wave's named follow-up | the actions' table reload (their file-manager dance: the request, the async wait, the heap alloc, the record copy) rides all-entries here (0x0202fd2c, 0x020301c8, 0x02032544, 0x02032618 — every one dispatch-callable), but the file manager's async states are their documented reverse engineering, and the dance needs them verified against a real ROM before a port ships on them (the GPC2 rule). Until then the names keep the old language until the next field load. Unblock: one file request's state watched on a real ROM, then the dance as a second dispatch state machine beside the session one |
| The title's text and logo | M6 | blocked on the heap redirect (a ROM-dive owner task) | their reload parses into memory of its own: the group node's heap is redirected to a scratch region through two hooks inside the parsers (ov023 0x021FA670, 0x021F7AD0 — mid-function, r8/r10 = the parsing object; the camera-clamp class: a wrap cannot reach a register computed mid-function). Without the redirect a reload leaks into the title's group heap with every change. Until then the title keeps its language until the next boot — this fork's own boot-time setting answers it there. Unblock: the parsers' group-node lookup from the ROM (a patches.txt word study, fail-closed), or the heap word written ahead of the load-step reset once the node is reachable |
| Battle stats position (Left/Center/Right) | M6 | struck: the fork's two-corner layout is its own answer | their single-column placement exists to keep their inset pieces out of the 3D; this fork's dynamic widescreen stacks the panels in the bottom left by design (the same class as their Auto: the layouts own the placement). Re-decided when M7's Android layout work needs a portrait arrangement |

**Struck: deliberately not ported (dated reasons):**

| Feature | Reason (2026-12-09, the M6 dive) |
|---|---|
| The 2nd-screen overlay's layout half (the stacked/beside/over switching, the inset below, the corner, the opacity, the battle pieces' cut) | already covered here, differently: this fork's own layouts (F2: stacked, side by side, corner, Basic Widescreen with K/I/O, Dynamic Widescreen) draw the second screen over the main one with the see-through fill — a port would be a second, weaker mechanism for shipped outcomes (the same strike class as analog movement in M4) |
| UI size's 2D half (the presenter scaling the BG layers) | the arbitration against HD text: the 2D windows' letters are redrawn at the composed size by runtime/text_hd.c, so scaling the layers would leave the HD letters misplaced; the widescreen layouts' moved-right windows are this fork's own answer to the same question |
| The stylus arrow, the dead zones, the interact prompt's touch area | all mid-function satellites of the UI size (their own toml: inside the arrow's draw and the prompt's touch test); the arrow is this fork's own g_gx_hide tag mechanism's, and the prompt's area rides the same struck 2D touch question |
| Japanese (their ja_font / ja_convert) | their own rule: the JP half only on a JP-carrying cartridge; this fork's region set is USA-first with the European ROM beside it (tools/region.py) — no JP cartridge in scope, and the game itself maps a language its files lack to English |

**The strike record final (every out-of-scope entry dated, 2026-12-09):**
mouse menus, touch buttons and the virtual stylus — absorbed by M7's
own input layer, as the plan held (their hover needs a pointer over the
window, their buttons a touch layer this fork's input does not have
yet; M7's Android input work builds it); the netplay relay (coturn) —
this fork keeps its own (docs/RELEASE.md), final. No `?` cell is left
in the interaction matrix (docs/OPTIONS.md; every M6 cell is supported
and named to its code path). The M5 Fast-mode row's re-decision, which
this wave owed: struck for good — the Enhanced mode answers smoothness
by resolution (their interpolation is their renderer's own, a gpu3d.c/
gl_render.c change, not a port), and this wave's display arbitration
adds the final reason: the pixel-space pass is the port's to compose
with (the UI size does), not to fork.

### M7 — Android (the platform, landed 2026-12-09: the payload builds, the APK assembles, the GPU pass blocked with its named unblock)

**Shipped** (each the CI android job proves, no ROM in it, as everywhere
here):

- **The payload on Android.** The same generated code and runtime,
  compiled by the NDK's clang for aarch64 (`make android`: libdqix.so,
  the shared library the SDL2 activity calls, holding SDL_main — the
  same entry the desktop's dqix binary has; SDL2 for arm64 built from
  its own pinned source by `make android-sdl2`). The one platform gap
  bionic had — no `makecontext`/`swapcontext` (the NDK ships only
  aborting stubs) — is closed in the fork's own coroutine switch
  (runtime/coro.h + runtime/coro_aarch64.c: the naked aarch64
  switch, the callee-saved set
  ucontext itself saves, no frame of its own so the stack cannot drift),
  and the session scheduler's hosted consoles ride it too (session.c's
  aarch64 branches beside the fiber and ucontext ones). The proof runs
  without a device: tests/coro, built for aarch64 and driven under qemu
  in CI — a thousand switches with the callee-saved state held, and
  switching from inside five-deep recursion with no drift, the same
  shapes the game's scheduling runs on.
- **The Gradle launcher APK** (android/, after their project, the MIT
  attribution kept in android/NOTICE): the manifest (the session net's
  one permission; touch and gamepad as optional features), the SDL2
  activity wrapper naming the two libraries, the versioning from the
  tags, the sideload-signing recipe. CI assembles it with the runtime
  payload staged (the player's own ROM build stages the same slot), and
  the artifact is uploaded.
- **Touch through the existing input layer.** By construction: SDL2 on
  Android delivers the touch as the mouse, the game's own input layer
  feeds it as the DS's stylus (the walk-any-direction stick drag works
  the same way), the gamepad rides SDL2's controller layer, and the
  in-game menu is the menu. No separate control path anywhere.
- **The APK joins the product archives.** package.py grows the platform
  the way the contract says to: a third per-platform archive
  (DQIX-Enhanced-<version>-Android-arm64.tar.gz — the APK template, the
  install text, the notice), the same two-download shape, one platform
  more; the tests hold it to the same names, contents, checksums and
  determinism (tests/packaging/test_artifact_contract.py). No ROM, no
  game code, in any of it — the first non-negotiable, kept: the APK
  template carries the runtime and SDL2 only, and the game's own code
  is built by the player from their own ROM (make android ROM=...,
  staged into the same jniLibs slot before gradle runs).
- **The saves, either way around.** The same files, the same formats:
  the game's folder on the device is the app's external dir over USB
  (data/dqix.nds, data/code, the saves beside them — the same layout
  the desktop's own folder holds), so a save from the Linux payload
  works on Android and back.

**Blocked, with their named unblocks** (docs/REVIEW.md's M7 section):

- **Enhanced 3D + HD text on an Android GPU.** The renderer is desktop
  GLSL 330 core; Android speaks GLES 3.x. The pass (the version, the
  precision qualifiers, the context attributes) is written against a
  real device, not blind — the first Android pass runs Classic, the GL
  context failing and the game falling back to its own software
  renderer exactly as on a desktop without GL (frontend_sdl.c's own
  fallback). Unblock: an Adreno 6xx / Mali-G7x class device, GLES 3.1+,
  the shaders moved to ES and the capture compared.
- **The end-to-end on hardware.** The CI runners have no GPU and no KVM
  for an emulator (a software-emulated arm64 system image crawls past
  usefulness — the emulator's limits recorded, not pretended away).
  Unblock: the same device pass as above: install, boot, the touch
  stylus, one battle, one save round-trip against the Linux payload's.

**Decided** (the M6 strike record's deferred input features, dated
2026-12-09): the on-screen touch buttons and the virtual stylus are
struck for this pass — the single-touch stylus and the gamepad cover
the controls, and a button layer would need the per-device layout work
only real hardware can verify; the mouse menus' hover logic stays with
them (a pointer over the window is a desktop's question). Re-decided
when the Android UI pass lands with the GLES work.

**Decided** (the Android job's first compile found it, dated 2026-12-09):
bionic below API 26 has no POSIX `shm_open`, and the payload builds at
API 24 — so the linked-console session strikes on Android this pass.
The air's named block (runtime/air.c) is what the fork+exec'd hidden
consoles and the dqixcore copies rejoin the session by, and nothing
in-process stands in for that on a phone, which is one console anyway:
the session start fails its own honest way ("could not set up the
shared memory"), the wireless layer takes its solo path, and the relay
is untouched (it never used the air). The cheats mailboxes stay — one
process's own anonymous block (runtime/mod_cheats.c), private by
construction. Re-decided when the device floor passes 26 or dqixcore
ships for Android; both ride the blocked hardware pass.

**Decided** (the Android job's second and third compile-and-link
findings, dated 2026-12-09): bionic ships C11 `timespec_get` only from
API 29 (the macro `TIME_UTC` is defined on every level — the guard
cannot be the macro, it must be the platform), so the 2D frame timer
(runtime/gpu2d.c) reads `clock_gettime(CLOCK_MONOTONIC)` on bionic —
bionic's own headers' answer, and the clock every other `ms_now` in
the runtime already uses; the MinGW QPC fallback and the timespec_get
paths are kept as they were. And the aarch64 switch's asm moved out of
runtime/coro.h into runtime/coro_aarch64.c, one definition: asm at
header scope was one definition per includer, and threads.c and
session.c both ride the switch — the payload's link caught the
duplicate symbols (a gap only the Android branch emits; the desktop
paths take fiber or ucontext and define no asm). Both fixes are
pre-emptive-shaped: the whole runtime now compiles and strictly links
for aarch64 against the NDK's API-24 bionic locally, so no further
bionic gap is left to find one CI run at a time.

**Decided** (the Android job's first link reached Gradle, dated
2026-12-09): the compile-and-link bionic gaps closed, the APK step ran
for the first time and AAPT refused the launcher icon — adaptive icons
need API 26 and the payload's floor is 24. The adaptive star moved
under `mipmap-anydpi-v26/` (26+ keeps the adaptive shape), and API
24/25 take the same nine-pointed star rasterised into the classic
`mipmap-mdpi..xxxhdpi/ic_launcher.png` set — ours drawn from shapes
either way, never ROM-derived art (the first non-negotiable). With it,
the ownership map's regeneration was made honest too: the coro switch's
new file had gone untracked when `--write` last ran, so the doc was
stale against the tree — the check caught it, as the check is there to.

**Decided** (the owner's first device install, dated 2026-12-09): the
template APK, sideloaded, died inside its own load — dlopen could not
locate `g_recomp_func_count`, the first in relocation order of the
fixed surface the runtime imports from the game's generated code: both
CPUs' function tables and their counts (runtime/dispatch.c), and every
hook chain's advance, the `wrap_X_orig` the runtime's own `wrap_X`
calls and the generated code defines (the chain hops the runtime's
wraps down to the game's code, recomp/build.py's wrap emission —
fifty-one of them across the mod files). The template payload linked
the runtime alone, and a shared library with undefined symbols links
fine but cannot load — the failure waited for a phone to happen. The
decision: the empty game surface (runtime/stub_game.c) rides in CI's
payload — the tables empty, the counts zero, every chain advance an
empty landing (none can run: the template never boots the game), all
ROM-free by construction — so the template starts, finds no
`data/dqix.nds` and shows its own USB-instructions message
(exe_main.c): the app explains itself on an empty launch, exactly the
promise the product makes. The payload link turns strict
(`--no-undefined`, the tables and a named chain advance asserted
defined in the linked library), so a payload that cannot load fails
CI at link time, never again on a device — and a runtime hook added
without its stub entry names itself right there, the link refusing
it. A player's ROM build is untouched: build.mk filters the stub out
of every non-CI build, and the real generated tables and chains ride
in instead.

The old plan row follows: the payload built for Android (aarch64 NDK,
the SDL2 frontend), a Gradle launcher APK (their `android/` as the MIT
reference, attribution kept), the Enhanced 3D and HD text validated on
an Android GPU, touch through the existing input layer.

### M8 — Android, the launcher in the APK (the product's own first screen, landed 2026-12-09: the same launcher + payload system, the payload and the source directly integrated in the one download, Android in the RecompLauncher zips)

The owner's call after the first device install: the template APK
starts (the M7 fix-up's empty surface) and explains itself over USB —
and the USB step is the PC-shaped hole in the product. M8 closes it
the way the desktop is closed: the same launcher + payload system, the
player picking the ROM and the workspace folder **on the phone**. One
download, the whole product — the launcher, the payload, and the
source the contract ships, all integrated in the APK.

**Shipped** (each the CI android job and the local suites prove, no
ROM in any of it, as everywhere here):

- **The launcher** (android/.../LauncherActivity.java): the app's own
  first screen. Choose the ROM (the system picker, .nds or a .zip with
  one inside — the same rule the desktop's BUILD scripts hold), choose
  the workspace folder (the app's own external dirs per mounted volume
  plus the internal one — the folders the game's files can live in as
  plain paths, which is what the runtime's I/O is; the choice persists,
  the free space is shown, USB still reaches them all), then Prepare
  and Play. DQIXActivity (the SDL2 game) is launched by the launcher,
  not the home screen; its empty-folder message re-aims at the
  launcher first (exe_main.c).
- **The prepare, on the device** (runtime/rom_extract.c +
  runtime/android_launcher.c): the payload's own extractor — the C
  port of tools/extract_rom.py, **byte for byte** (tests/packaging/
  test_rom_extract.py: a synthetic ROM, built by the test from the
  public NDS format — never a real one — through both extractors, the
  trees compared file for file, byte for byte), with the header check
  of tools/check-rom.py (the game named in the launcher, YDQE/YDQP
  known, YDQJ warned, unknown codes passed as the legacy script did).
  A folder a phone prepares is the desktop build's own game folder —
  and a malformed ROM fails with one human line, never a crash.
- **The game runs with no compiled generated code.** The template's
  empty tables were an M7 packaging fact; dispatch.c always fell to
  the interpreter for any address outside them, so the all-interpreted
  game runs by construction. The one thing it could not do was pass
  time: generated code feeds each instruction's cycle estimate to
  g_cyc/g_cyc7 and hands the budget over at function entries and loop
  heads (RECOMP_CYC/RECOMP_ENTER/RECOMP_LOOP), and interpreted code
  did neither — an all-interpreted game waits on its first VBlank
  forever. interp.c now feeds the same estimate (the same classes:
  data-processing 1, loads 2, ldm/stm 1 + 1 per register, multiplies
  3, control transfers +2) into the same counters, per CPU, and
  hands the budget over between instructions (tests/interp: the exact
  totals pinned — the loop's 1024, the failed conditional's counted
  cycle, both CPUs' horizons, 512 and the ARM7's 2048). The desktop's
  own anti-piracy functions ride the same counter now — a strictly
  more faithful estimate, their cycles were simply missing before.
- **The source, directly integrated in the APK** (make
  android-source: git archive of HEAD under `source/`, the same
  tracked tree the source archive ships): the two-download contract,
  one download on Android — the launcher's "Export the source"
  writes it into the workspace, the layout the desktop launcher
  searches beside itself. CI builds it into every APK and asserts it
  is there (unzip -l on the artifact); a local build without it gets
  an honest message, not a broken button.
- **Android in the RecompLauncher zips** (tools/make-release.py
  --apk): DQIX-Enhanced-\<version\>-Android-arm64.zip — the APK (named
  for the family), ANDROID.txt (the five-step install), and
  recomplauncher.json, the same manifest beside it. The release
  workflow builds the APK at the tag — the same recipe the android CI
  job proves on every push, SDL2 from source, the strict payload
  link, the source asset, gradle — because the APK is a build output,
  and what the zips carry is what the tag's own tree builds
  (tests/packaging/test_android_launcher.py: the zip's exact shape,
  and no ROM or game code in it).
- **The phone's own console, and its export** (the M8 follow-through,
  2026-12-09, after the owner's first Play crashed with nothing to
  read): Android drops the native stdout and stderr into /dev/null —
  SDL2 routes nothing to logcat (the M7 note saying it did was wrong,
  corrected) — so every rt_log and rt_fatal line the runtime ever
  printed on a phone died in silence. The run writes its own log now:
  **last-run.log**, in the workspace (runtime/android_log.c — the
  standard streams dup2'd into it, unbuffered, so a crash keeps its
  tail), the crash's own line before the system's tombstone (SIGSEGV
  and its kin: the signal, the fault address, the pc/lr/sp on arm64),
  a kept **last-run-crash.log** (a run without a clean end survives
  the re-run that follows it — "the last log" means the last crash),
  SIGPIPE ignored (the network goes away under a backgrounded game;
  the relay's writes must not die for it — a plausible death for the
  first Play too), and a logcat mirror (`adb logcat -s dqix`) for the
  live path. The launcher keeps its own **launcher.log** beside it
  (every step, a Java crash's stack included — its uncaught handler
  writes before re-throwing), and **Export the log** sends it all as
  one text file wherever the player wants it (the device's own line
  first, both logs, the kept crash, the newest reports/ folder).
  **Profiling rides the same line**: every ten seconds the log carries
  the fps, where the frame's milliseconds go (game, 2D, GL, present —
  the PerfRec ring the bug reports already ship) and the interpreter's
  own pace (g_interp_steps) — the numbers that say whether this phone
  runs the template's all-interpreted game full speed or wants the
  player's own ROM build. The device log's behaviour is proven on a
  host harness (the x86_64 path is glibc's own: the file appears, the
  crash line lands, the clean end is written, the re-run keeps the
  crash) and its surface held by test_android_launcher.py. The
  workspace the launcher chose is handed to the game itself at Play
  now (DQIXActivity passes it as the one SDL argument, exe_main.c
  chdirs to it) — before, only the default folder matched, and a
  removable card or the internal one would have shown the app's
  empty-folder message at Play.

- **The GL pass: GLES on Android, the renderer untouched** (the M8
  follow-through's second wave, 2026-12-09, the day the exported log
  itself arrived and named the crash): the owner's first Play, read
  from the log, died at `SDL_CreateWindow failed: Could not
  initialize OpenGL / GLES library` — and the reason was the request,
  not the device: try_gl asked desktop SDL for a 3.3 core context,
  Android's one library set is GLES, and SDL puts SDL_WINDOW_OPENGL on
  every window there (its backend is EGL), so the desktop profile
  poisoned even the software fallback's window. Three changes, none in
  the renderer's own drawing:
  1. **The request** (frontend_sdl.c): Android asks an **ES 3.2**
     context now — the version that carries the indexed per-draw-buffer
     state (glColorMaski, glEnablei/glDisablei) the DS's translucency
     rules use on the renderer's second output (the attribute buffer:
     polygon ids and fog flags must never blend, and the shadow mask
     writes neither buffer — desktop GL 3.3 and ES 3.2, exactly the
     two the code now runs on).
  2. **The translation** (runtime/glsl_es.c): the shaders are GLSL 330
     core, and ES 300 is the same language for everything they use
     minus three things — the version line, the default precision ES
     requires (highp float, int, and the three sampler types: the fog
     reads 24-bit depth out of a colour, and a lowp sampler would eat
     it), and `noperspective` (ES has no screen-linear interpolation;
     only the edge weights' barycentrics use it, and they go
     perspective-correct — the same falloff to zero at each edge,
     distributed slightly differently along a perspective view). One
     pure function, applied at compile() on Android only; the desktop
     takes the sources as they are. The pass is held by
     tests/packaging/test_gles_pass.py: every one of gl_render.c's own
     shaders through the real function, then **glslangValidator
     compiles the translation as ES 300 in CI** (glslang-tools in the
     checks job) — written against a compiler, not blind, before the
     first device run.
  3. **The clean death** (frontend_sdl.c, fatal_start): a startup
     failure now ends the process itself — the message, the device
     log's own end marker, `_exit` — where the first Play's exit(1)
     ran the atexit chain into the SIGSEGV that followed its own
     summary in the log (and the launcher reopening four seconds
     later). The desktop keeps the exit(1) it always had.
  Below ES 3.2 the GL renderer refuses by name (`no per-draw-buffer
  state (OpenGL ES 3.2 needed)`) and the software renderer answers —
  the software fallback's window works again too, its library load
  healed by the ES profile — so every Android plays (Classic below
  3.2, Enhanced on 3.2); the POCO F1's Adreno 630 is a 3.2.

**Blocked, with their named unblocks** (docs/REVIEW.md's M8 section):

- **The interpreter's speed on a device.** The all-interpreted game
  is correct by construction (the interpreter was always the
  fallback; the semantics suite runs whole programs through it against
  native-compiled results), and now it passes time — but whether a
  phone plays it at full speed is the device's own number. The
  full-speed path stays open beside it: build the payload from the
  ROM on the PC (make android ROM=...) and install your own APK over
  the launcher's — the same workspace, the same saves. Unblock: one
  boot-to-title with the frame rate read on the owner's device.
- **The launcher's own hardware pass.** Pick the ROM, pick the
  workspace, prepare, play, a save round-trip — the whole flow on a
  real phone, and the crash that started this follow-through read
  from its own exported log (the device log exists precisely so the
  next device run names its crash instead of dying silently).
  Unblock: the same device pass.

The old plan row follows: the Android job in CI green; the release
published — or the relay gate carrying a dated owner task.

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

| Feature | Reason (final, 2026-12-09 at the M6 close) |
|---|---|
| Mouse-friendly menus | hover needs a pointer over the window — absorbed by M7's own input layer, as M1 held; the M6 close took the re-decision it owed: final |
| Touch buttons / virtual stylus | same: M7's input layer absorbs them — final at the M6 close |
| Netplay relay (coturn) | the fork keeps its own relay (docs/RELEASE.md) — final at the M6 close |

## The address discipline (M1's proof)

DQ9Recompiled's sites are EU (YDQP) addresses; this fork is USA-first and
`tools/region.py` moves main-module addresses for the European ROM (its
`EUR_SHIFTS`: +8 from 0x0200F3B8, +0x10 from 0x0200FB20; the overlays,
ITCM, DTCM and the data never move). A port's addresses are therefore
written USA-first in `wrap.txt` / `patches.txt`, and `region.py` carries
them to the European build. A site below 0x0200F3B8 in main, or anywhere
in an overlay or the data, is the same address in both regions — skip
intros' two sites are of that kind, proven from the shift table. The
first moving sites shipped are M2's (skip text 02065990, the canvass
checker 0205e488, the gathering emptier 0208ec04 — all main-module, all
+0x10; the shift was confirmed live: the relocs' USA call 0208EA5C →
0208EC04 matches DQ9Recompiled's EU site 0208EA6C → 0208EC14 exactly).
No address is trusted on paper alone at ship time: unverified sites
fail closed (off by default, the REVIEW.md row, the GPC2 rule).

## The cost measured (M1's number, M2's band)

One port of cost class S = 1 wrap entry + one `runtime/<feature>.c`
(~100 lines) + the option's six marks + 1 harness + 2 packaging tests.
Skip intros, measured by `tests/skip_intros`: the wrap runs **once per
boot** — on 5.05 ns, off 1.74 ns per call (one read and two writes at
most); per-frame cost is zero, for the wrap sits on the boot sequence,
not in any frame's path. M2's band (measured by `tests/convenience`,
docs/PERF.md): skip text 33.4 ns on / 2.1 ns off per call (the only
per-frame wrap, and only while a message prints), gathering spots 0.4 ns
on (the skip beats the pass-through), canvass grace 2.3 ns on / 2.2 ns
off. Every M2 port came in at the S class the map predicted: the band
held. M3's band (measured by tests/datawave, docs/PERF.md): the two
option ports came in at the S class the map predicted (zoom indoors
1.8 ns on / 2.3 ns off per flight call, billboard quads 2.0-2.1 ns per
command in the 3D pass); the multipliers — the M-class arbitration
port — cost 12.0/6.9 ns per hit, 52.7/2.3 ns once per battle and
2.4 ns per RNG roll (the caller gate), all inside the M1 S-class band
except the once-per-battle rewards write, which is the feature. M4's band
(measured by tests/camerawave, docs/PERF.md): the near wrap — the wave's
only per-frame wrap — 2.1 ns off, ~172 ns on per camera build with the
scene gates (~20 bus reads, the harness's bounds-checked window; the real
bus is a direct array) and the apply's restore in the pass; the fog wrap
~523 ns on, once per frame. M5's band (measured by tests/speedwave,
docs/PERF.md): the pace wrap 2.1 ns off (and nothing read at all with no
cap set) / 17.9 ns on per VBlank (the scene sampled); the 60 FPS VBlank
wrap 2.1 / 10.3 ns; the float-to-int wrap 2.2 ns both ways (one compare
past the gate). M6's band (measured by tests/displaywave,
docs/PERF.md): the exact read 2.2 ns off / 88.5 ns on per swap in
battle (the panel-manager chain, about forty bus reads - cheaper than
the picture scan it replaces, not dearer); the UI size window wrap 4.5
off / 98.8 ns on (the scene gates plus the eight GX writes); the
choice wrap 7.7 / 112.3 ns; the language swap wrap 2.1 off / 2.2 ns on
with nothing pending (a switch reloads once, at a pass boundary). CI
seconds: the plan-open Checks run was
#27; the M1 and M2 close runs are
recorded in the evidence log in git history — the harness adds under one
second to the suite.
