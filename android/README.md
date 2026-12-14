# The Android port (the port plan's M7, the launcher M8)

The product on Android: the same game — the same runtime, the same SDL2
frontend — as one APK that is the whole product: the launcher, the
payload, and the source, all integrated. The player picks their ROM and
the workspace folder **on the phone**, the app prepares the game folder
itself, and the game runs. No PC, no USB push, no game code in the
download (the plan's first non-negotiable, kept: your own cartridge
dump becomes the game on your own device).

## Play it (your phone, your ROM)

1. Install the APK (allow "unknown sources" for your browser or file
   app when asked).
2. Open **DQIX Enhanced** — the launcher is the app's own first screen.
3. **Choose the ROM**: your own Dragon Quest IX dump (.nds, or a .zip
   with one inside) — the USA (YDQE) or European (YDQP) version.
4. **Choose the workspace folder**: the app offers the folders its
   files can live in as plain paths (its own external dir on each
   mounted volume — the one over-USB reachable — plus the internal
   one). The saves, the settings and everything else the game writes
   live there; the choice persists.
5. **Prepare the game folder**, then **Play**.

The prepare step is the payload's own extractor (runtime/rom_extract.c,
the C port of the build's `tools/extract_rom.py`, held byte-identical
to it by a test), so the folder your phone prepares is the desktop
build's own game folder: a save from the Linux payload works here and
back, over USB or not.

The HD text's fonts — the menu's text (`fonts/labels.bin`) and the
letters (`fonts/main.ttf`, `fonts/small.ttf`) — ride in the APK
(`make android-fonts`) and are copied into the workspace at start
(DQIXActivity), the same `fonts/` folder the desktop's game folder
carries; a workspace pushed over USB gets them the same way.

The game plays the workspace you chose in the launcher, wherever it
is — that choice is handed to the game itself at Play (DQIXActivity
passes it to the payload), so a removable card or the internal folder
plays exactly like the default one.

The game runs through the runtime's own interpreter this way (the
template's tables are empty — no game code in the download — and the
interpreter is the runtime's fallback for any address outside them).
Whether your phone plays it at full speed is the device's own number
(docs/REVIEW.md's M8 row); the full-speed recompiled game is the PC path
below, installing over this one with the same workspace and the same
saves.

**Export the source** (the launcher's button) writes the source the
contract ships into the workspace (`source/`, the same tracked tree the
source archive carries — the two-download contract, one download on
Android).

## When it crashes: the log

The phone has no console — Android drops the native stdout and stderr
into /dev/null — so the run writes its own log: **last-run.log**, in
the workspace, everything the game prints (every line lands there
unbuffered, and a crash keeps its tail), the crash's own line before
the system's tombstone (the signal, the fault address, the pc/lr/sp),
and a kept **last-run-crash.log** — a run that died without a clean
end is preserved, so the crash survives the re-run that follows it.
The launcher's own steps land in **launcher.log** beside it, a Java
crash included (its uncaught handler writes the stack).

**Export the log** (the launcher's button) sends all of it — the
device's own line, both logs, the kept crash, and the newest bug
report (reports/, the F10/crash folder) — as one text file wherever you
want it. A crash on a phone leaves its own trail now; send that file
with any report. While the game runs, the same lines are on logcat
(`adb logcat -s dqix`), and every ten seconds a perf line — the fps,
where the frame's milliseconds go, and the interpreter's pace — lands
in the log: the numbers that say whether your phone runs the
template's all-interpreted game full speed or wants your own ROM build
(the full-speed path below).

## The other two paths (kept open)

**Over USB** — the workspace folders are the app's own external dirs
(`Android/data/com.rakmahefa.dqix/files/...`), reachable over MTP: put
`data/dqix.nds` and `data/code` (from any desktop build) into the
workspace the launcher chose, and the launcher sees them as prepared.

**The full-speed APK, built on your PC** — the recompiled game at the
desktop's own speed:

```sh
make android-sdl2              # SDL2 for arm64, the NDK (downloaded, built, installed)
make android ROM=path/to/dq9.nds   # the payload: libdqix.so, staged into the APK's jniLibs
make android-source            # the source asset (the launcher's Export button)
cd android && gradle assembleRelease   # the installable APK
adb install -r app/build/outputs/apk/release/app-release.apk
```

- No ROM in any artifact, ever: the APK template is public, the game's
  own code is only ever in a payload built yourself — and the launcher
  runs either way (a prepared workspace is a prepared workspace).
- The signature: create `android/keystore/sideload.jks` (the recipe is
  in `app/build.gradle.kts`) so an update installs over the old copy
  and the saves stay; without it, debug signing makes every build a
  different signer.

## The touch and the controls

Touch is the stylus, one finger: SDL2 delivers it as the mouse, the
game's existing input layer feeds it as the DS's own touch, and the
stick-walk (a stylus drag at the field's middle, `walk_any_direction`)
works the same way. A gamepad works without any touch at all — the
D-pad walks, the buttons press, the menus open (Select + Start or the
guide button): SDL2's controller layer, the game's own mappings. The
in-game menu (the one the desktop uses without a menu bar) is the menu
on Android.

## The state of it (what works, what waits)

What is verified: the whole runtime compiles for aarch64 with the NDK
and links into a `libdqix.so` that loads (CI, the android job — the
link strict, `--no-undefined`, the empty game surface riding in: no
ROM in CI, so both CPUs' function tables are empty and the template
APK starts on a device, showing its own message instead of dying
inside its own load — the owner's first device install caught that
exact death before the surface existed); the coroutine switch that
carries the game's threads (runtime/coro.h — bionic has no
`makecontext`, so aarch64 has its own; proven by tests/coro under
qemu); the on-device extractor byte-identical to the build's own
(tests/packaging/test_rom_extract.py, a synthetic ROM — never a real
one); the interpreter's timing (tests/interp: the exact totals, both
CPUs' counters and horizons); the launcher's own surface, the device
log and the Android zip's contract (tests/packaging/
test_android_launcher.py); the APK assembles with the source asset in
it (CI, asserted on the artifact); the device log's own behaviour (the
file appears, the crash line lands, the clean end is written, the
re-run keeps the crash log — the same x86_64 logic proven on a host
harness, the arm64 register line carried for the device).

What is blocked, each with its unblock (docs/REVIEW.md's M7 and M8
sections): the **Enhanced 3D + HD text on an Android GPU** — the GL
pass itself is written now (the M8 follow-through's second wave, after
the owner's first Play named the crash in its own exported log): the
request is an ES 3.2 context, the shaders are translated to ES 300 at
load (runtime/glsl_es.c — version, precision, noperspective), every
translation held by glslangValidator in CI, and the desktop-only
symbols load as optional. Below ES 3.2 the GL renderer refuses by
name and the game runs its own software renderer (Classic), exactly
as on a desktop without GL; on an ES 3.2 GPU (the Adreno 6xx class)
the Enhanced renderer is the path. The unblock that stays: the
device's own GPU pass — the `GL renderer:` line in the log, and the
picture compared against the desktop's. The **end-to-end on
hardware** — the launcher's own flow (pick the ROM, pick the
workspace, prepare, play, a save round-trip) and the interpreter's
speed on the device: the same device pass, the frame rate read, the
limits recorded rather than pretended. The on-screen touch buttons
and the virtual stylus: decided against for this pass — the stylus
and the gamepad cover the controls, and a button layer would need the
per-device layout work only a real device can verify (the M6 strike
record's decision, dated).

## Attribution

`android/` is after DQ9Recompiled's own android project
(birabittoh, MIT — NOTICE beside this file), with the fork's own
package, SDL2 in place of SDL3, the versioning and signing recipe, the
launcher (the port plan's M8), and the no-ROM payload flow that is
this fork's rule. SDL2 is zlib-licensed and built from its own source
by `make android-sdl2`.
