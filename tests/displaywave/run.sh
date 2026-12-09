#!/bin/sh
# The M6 ports' proof harness (runtime/second_screen.c, text_box.c,
# language.c): what each wrap reads and writes and when, off versus on,
# the gates (the scene, the resolution floor, the choice-list flags, the
# session-live check), and the measured cost of one pass. Run by
# tests/packaging/test_ports.py (and so by `make test` and CI).
set -e
cd "$(dirname "$0")"
C=${CC:-cc}
W=${TMPDIR:-/tmp}/m6ports.$$; mkdir -p $W; trap 'rm -rf $W' EXIT
$C -O1 -g -Wall -Wextra -Wno-unused-parameter -I../../runtime \
    harness.c ../../runtime/second_screen.c ../../runtime/text_box.c ../../runtime/language.c -lm -o $W/harness
cd $W && $W/harness
