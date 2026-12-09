#!/bin/sh
# The interpreter's time (runtime/interp.c) on its own: a fake bus, a
# Core per CPU, the empty dispatch, and the counted budget. Run by
# tests/packaging/test_interp_timing.py; `make test` and CI prove the
# all-interpreted game can pass emulated time (the Android launcher's
# payload) — the desktop's own anti-piracy functions ride the same
# counter now.
set -e
cd "$(dirname "$0")"
C=${CC:-cc}
W=${TMPDIR:-/tmp}/m8interp.$$; mkdir -p $W; trap 'rm -rf $W' EXIT
$C -O2 -g -Wall -Wextra -Wno-unused-parameter -I../../runtime \
    harness.c ../../runtime/interp.c ../../runtime/threads_hle.c -o $W/harness
cd $W && $W/harness
