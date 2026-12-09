#!/bin/sh
set -eu
cd "$(dirname "$0")"
C=${CC:-cc}
CFLAGS_EXTRA=${CFLAGS_EXTRA:-}
LDFLAGS_EXTRA=${LDFLAGS_EXTRA:-}
RUNNER=${RUNNER:-}
W=${TMPDIR:-/tmp}/threads-hle.$$
mkdir -p "$W"
trap 'rm -rf "$W"' EXIT

run_binary() {
    if [ -n "$RUNNER" ]; then "$RUNNER" "$1"; else "$1"; fi
}

COMMON="../../runtime/dispatch.c ../../runtime/threads_hle.c"
FLAGS="-O2 -g -Wall -Wextra -Werror -ffunction-sections -fdata-sections -I../../runtime"
# Extra flags let CI compile the same harness for Android arm64 and run it in QEMU.
# shellcheck disable=SC2086
"$C" $FLAGS $CFLAGS_EXTRA harness.c $COMMON $LDFLAGS_EXTRA \
    -Wl,--gc-sections -o "$W/harness"
run_binary "$W/harness"
# shellcheck disable=SC2086
"$C" $FLAGS $CFLAGS_EXTRA override_harness.c $COMMON $LDFLAGS_EXTRA \
    -Wl,--gc-sections -o "$W/override-harness"
run_binary "$W/override-harness"
