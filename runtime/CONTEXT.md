# runtime — C runtime and fork features

One job: provide the host implementation the recompiled game runs on, and implement this fork's wraps and quality-of-life features.

## Inputs

- Working (this run): `build/recomp/`, `build/recomp7/` generated C (link inputs)
- Reference (every run): `docs/options.json` and `docs/OPTIONS.md` (option keys, maturity, rollback), `wrap.txt` (wrap names and addresses), `docs/PORTS.md` (each port's mechanism, sites, evidence)
- Reference (every run): `wrap.txt` markers, `patches.txt`, `hle.txt`, `hle7.txt` when touching dispatch/interp hooks

## Process

1. Locate the feature: each wrap file sits beside its header and has a matching test folder below (see table).
2. Follow the option contract in `docs/options.json`: off by default unless shipped, fail closed on unverified addresses, record rollback.
3. Keep runtime changes additive where the file is upstream-shared (see `tools/ownership.py` categories `shared`/`upstream`).
4. Build with `make build ROM=...` (uses `build.mk`, whose file lists exclude platform-specific sources per `FRONTEND`).

| Feature (fork file) | Option / doc | Proof |
|---|---|---|
| `skip_intros.c` | `skip_intros` | `tests/skip_intros/` |
| `skip_text.c`, `gathering_spots.c`, `canvass_exchange.c` | `skip_text`, `gathering_spots`, `canvass_grace` | `tests/convenience/` |
| `battle_mult.c`, `zoom_indoors.c`, `billboard_quads.c` | `battle_multipliers`, `zoom_indoors`, `billboard_quads` | `tests/datawave/` |
| `camera_zoom.c` | `camera_zoom` | `tests/camerawave/` |
| `fast_forward.c`, `frame_rate.c` | fast forward speed, `fps60` | `tests/speedwave/` |
| `second_screen.c`, `text_box.c`, `language.c` | `battle_hud_exact`, `ui_size`, `language_hot_switch` | `tests/displaywave/` |
| `journal.c`, `safe_save.c` | `journal`, `safe_saves` | `tests/journal/`, `tests/saves/` |
| `cheats.c`, `mod_cheats.c` | cheats menus | `tests/packaging/` |
| `air.c`, `relay*.c`, `net.c` | online sessions | `tests/relay_bench/`, `tests/relay_tls/` |
| `coro*.c`, `interp.c`, `rom_extract.c`, `android_*.c` | Android / interpreter | `tests/coro/`, `tests/interp/`, `tests/rom_extract/` |
| `gpu3d.c`, `gl_render.c`, `frontend_sdl.c` | display modes and options | `tests/golden/`, `tests/gpu3d/`, `tests/gles_pass/` |

Do NOT load: the whole runtime for one wrapper; read the wrapper, its header and its test only.

## Outputs

- Runtime object files under `build/obj/rt/` (via `build.mk`) and linked into `game/dqixcore.so` — never committed.

## Check

- `python3 tests/semantics/run.py 2000` — core semantics.
- `python3 -m unittest discover -s tests/packaging -v` — option model, GLES pass, saves, journal, hooks contracts.
- `make golden` / `make golden-check` — Classic mode pixel identity and corpus cases.
- C harnesses run via their `tests/<feature>/run.sh`; a failing check stops the change.
