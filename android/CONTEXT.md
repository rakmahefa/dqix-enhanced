# android — Gradle launcher APK and arm64 payload

One job: package the Android launcher APK and its arm64 payload; no ROM ever enters the APK or any artifact.

## Inputs

- Working (this run): `build/recomp/`, `build/recomp7/` (recompiled code), `build/sdl2-android/prefix` (arm64 SDL2), `fonts/**` (asset via `make android-fonts`), tracked source (asset via `make android-source`)
- Reference (every run): `android/README.md` (complete flow), `Makefile` targets `android-sdl2`, `android`, `android-source`, `android-fonts`, `runtime/android_launcher.c`, `runtime/android_log.c`, `runtime/rom_extract.c`
- Do NOT load: `android/.gradle/` or build outputs; they are not tracked.

## Process

1. Build the arm64 payload: `make android` (requires the NDK and SDL2 built by `make android-sdl2`).
2. Stage optional assets: `make android-fonts`, `make android-source` (git archive of HEAD, deterministic).
3. Build the APK with Gradle in `android/` (`android/README.md`), or let CI do it in `.github/workflows/ci.yml` job `matrix-android`.
4. Never add `rom/`, saves, generated game code or local build output to the APK.

## Outputs

- `android/app/jniLibs/arm64-v8a/libdqix.so` and `libSDL2.so`, APK under `android/app/build/outputs/` — never committed.

## Check

- `python3 -m unittest discover -s tests/packaging` — includes `test_android_launcher.py`, `test_artifact_contract.py`, `test_release_artifact_separation.py`.
- CI job `matrix-android` builds the payload and APK; `tests/coro/` runs under qemu there.
