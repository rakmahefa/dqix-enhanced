#!/bin/sh
# Dragon Quest IX for PC on Linux (and the Steam Deck): turns your own DQIX ROM
# into the PC game, in the "game" folder next to this file.
#
#   ./BUILD.sh <your ROM>              build (a .nds, or a .zip with one inside)
#   ./BUILD.sh                         the first .nds in the "rom" folder, or the last ROM used
#   ./BUILD.sh --prepare <your ROM>    for RecompLauncher (recomplauncher.json "prepare"):
#                                      the same, and if it fails, its last line says why
#   ./BUILD.sh --tools                 only check the build tools
#
# Uses the system's gcc, make, python3 (with PyYAML) and SDL2's development
# files. Install them first:
#   Debian/Ubuntu: sudo apt install build-essential python3-yaml libsdl2-dev
#   Fedora:        sudo dnf install gcc make python3-pyyaml SDL2-devel
#   Arch:          sudo pacman -S base-devel python-yaml sdl2
cd "$(dirname "$0")" || exit 1

fail() { echo; echo "BUILD FAILED: $*"; exit 1; }

PREPARE= TOOLS_ONLY=
if [ "$1" = "--prepare" ]; then PREPARE=1; shift; fi
if [ "$1" = "--tools" ]; then TOOLS_ONLY=1; shift; fi

missing() {
    for t in gcc make python3 sdl2-config; do
        command -v "$t" >/dev/null 2>&1 || { echo "$t"; return 1; }
    done
    python3 -c "import yaml" >/dev/null 2>&1 || { echo "PyYAML (python3-yaml)"; return 1; }
}
MISSING=$(missing || true)
if [ -n "$MISSING" ]; then
    fail "missing build tool(s): $MISSING. Install gcc, make, python3 (with PyYAML) and SDL2's development files (see the top of BUILD.sh), then try again."
fi
echo "Build tools: this system's"
if [ -n "$TOOLS_ONLY" ]; then
    gcc --version | head -1 && make --version | head -1 && python3 --version && echo "SDL2 $(sdl2-config --version)" || fail "the build tools don't work."
    exit 0
fi
ROM="$1"
if [ -z "$ROM" ]; then
    for f in rom/*.nds rom/*.zip; do [ -f "$f" ] && { ROM="$f"; break; }; done
fi
if [ -z "$ROM" ] && [ -f rom/last-rom.txt ]; then ROM=$(cat rom/last-rom.txt); fi
[ -n "$ROM" ] || fail "no ROM given. Run ./BUILD.sh <your Dragon Quest IX .nds>, or put it in the \"rom\" folder."
[ -f "$ROM" ] || fail "the ROM wasn't found (\"$ROM\"). Choose your own Dragon Quest IX .nds file, or a .zip with it inside."

# a ROM in a zip: take the .nds out into the "rom" folder
mkdir -p rom
case "$ROM" in
*.zip|*.ZIP)
    NDS=$(python3 - "$ROM" rom <<'PY'
import sys, zipfile, os
try:
    z = zipfile.ZipFile(sys.argv[1])
    names = [n for n in z.namelist() if n.lower().endswith('.nds')]
    if names:
        out = os.path.join(sys.argv[2], os.path.basename(names[0]))
        with open(out, 'wb') as f: f.write(z.read(names[0]))
        print(out)
except Exception:
    pass
PY
)
    [ -n "$NDS" ] || fail "no Dragon Quest IX ROM was found in the zip. Choose the .nds file itself, or a .zip with the .nds in it."
    ROM="$NDS" ;;
esac
case "$ROM" in /*) ;; *) ROM="$(pwd)/$ROM" ;; esac
echo "$ROM" > rom/last-rom.txt
echo "ROM: $ROM"

JOBS=${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || nproc 2>/dev/null || echo 2)}
if make -f Makefile build ROM="$ROM" JOBS="$JOBS"; then
    echo
    echo "Finished. Play with game/play.sh (or game/dqix)."
    exit 0
fi
if [ -n "$PREPARE" ] && [ -f build/last-error.txt ]; then fail "while $(cat build/last-error.txt)"; fi
fail "the build failed; the text above says why."
