#!/bin/sh
# The M3 ports' proof harness (runtime/battle_mult.c, zoom_indoors.c,
# billboard_quads.c): what each wrap writes and when, off versus on, and
# the measured cost of one pass. Run by tests/packaging/test_ports.py
# (and so by `make test` and CI).
set -e
cd "$(dirname "$0")"
C=${CC:-cc}
W=${TMPDIR:-/tmp}/m3ports.$$; mkdir -p $W; trap 'rm -rf $W' EXIT
$C -O1 -g -Wall -Wextra -Wno-unused-parameter -I../../runtime \
    harness.c ../../runtime/battle_mult.c ../../runtime/zoom_indoors.c \
    ../../runtime/billboard_quads.c -lm -o $W/harness
cd $W && $W/harness
