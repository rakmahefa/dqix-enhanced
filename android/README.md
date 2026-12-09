# The Android port (the port plan's M7)

The product on Android: the same game — the same generated code, the same
runtime, the SDL2 frontend — as an arm64 shared library an SDL2 activity
calls, packaged into an installable APK. The Enhanced mode needs the
GPU validation pass (below); Classic runs by construction.

**This fork distributes no game code, ever** (the plan's first
non-negotiable): the APK template is public, the payload is built on
your own PC from your own ROM, and the two never meet in a download.

## Build it (your PC, your ROM)

Once, the toolchain: the [Android NDK](https://developer.android.com/ndk)
(any r26+), CMake, and a JDK 17 + Gradle 8.7+ for the APK.

```sh
make android-sdl2              # SDL2 for arm64, the NDK (downloaded, built, installed)
make android ROM=path/to/dq9.nds   # the payload: libdqix.so, staged into the APK's jniLibs
cd android && gradle assembleRelease   # the installable APK
adb install -r app/build/outputs/apk/release/app-release.apk
```

Then put the game's folder on the device, over USB (MTP), under
`Android/data/com.rakmahefa.dqix/files/`:

```
data/dqix.nds     your ROM (any region; the USA build is the default)
data/code/        the extracted code (make android builds it beside the payload)
```

The saves, settings.ini and everything else the game writes live beside
them, in the same folder — the same files the Linux payload writes, the
same formats, so a save from either side works on the other.

- No ROM in any artifact, ever: the APK carries the runtime and SDL2;
  the game's own code is only ever in a payload you built yourself.
- The signature: create `android/keystore/sideload.jks` (the recipe is in
  `app/build.gradle.kts`) so an update installs over the old copy and the
  saves stay; without it, debug signing makes every build a different
  signer.

## The touch and the controls

Touch is the stylus, one finger: SDL2 delivers it as the mouse, the
game's existing input layer feeds it as the DS's own touch, and the
stick-walk (a stylus drag at the field's middle, `walk_any_direction`)
works the same way. A gamepad works without any touch at all — the D-pad
walks, the buttons press, the menus open (Select + Start or the guide
button): SDL2's controller layer, the game's own mappings. The in-game
menu (the one the desktop uses without a menu bar) is the menu on
Android.

## The state of it (what works, what waits)

What is verified: the whole runtime compiles for aarch64 with the NDK
and links into a `libdqix.so` that loads (CI, the android job — the
link strict, `--no-undefined`, the empty game surface
`runtime/stub_game.c` riding in: no ROM in CI, so both CPUs' function
tables are empty and the template APK starts on a device, showing its
own empty-folder message instead of dying inside its own load — the
owner's first device install caught that exact death, a dlopen that
could not locate `g_recomp_func_count`, before the surface existed);
the coroutine switch that carries the game's threads (runtime/coro.h —
bionic has no `makecontext`, so aarch64 has its own; proven by
tests/coro under qemu, the same shape the game's scheduling runs on);
the APK assembles (CI, the packaging template, its payload loadable
by construction).

What is blocked, each with its unblock (docs/REVIEW.md's M7 section):
the **Enhanced 3D + HD text on an Android GPU** — the renderer is
desktop GLSL 330 core; Android speaks GLES 3.x, and that pass (the
version, the precision qualifiers, the context attributes) is written
against a real device, not blind. The first Android pass runs Classic
(the GL context fails, the game falls back to its own software
renderer, exactly as on a desktop without GL). The unblock: an Adreno
6xx / Mali-G7x class device, GLES 3.1+, the shaders moved to ES and
the capture compared. The **end-to-end on hardware**: the same device
pass (an emulator without KVM — the CI runners — crawls; the limits
are recorded rather than pretended away). The on-screen touch buttons
and the virtual stylus: decided against for this pass — the stylus and
the gamepad cover the controls, and a button layer would need the
per-device layout work only a real device can verify (the M6 strike
record's decision, dated).

## Attribution

`android/` is after DQ9Recompiled's own android project
(birabittoh, MIT — NOTICE beside this file), with the fork's own
package, SDL2 in place of SDL3, the versioning and signing recipe, and
the no-ROM payload flow that is this fork's rule. SDL2 is zlib-licensed
and built from its own source by `make android-sdl2`.
