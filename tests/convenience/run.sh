#!/bin/sh
# The M2 ports' proof harness (runtime/skip_text.c, gathering_spots.c,
# canvass_exchange.c): what each wrap writes and when, off versus on, and
# the measured cost of one pass. Run by tests/packaging/test_ports.py
# (and so by `make test` and CI).
set -e
cd "$(dirname "$0")"
C=${CC:-cc}
W=${TMPDIR:-/tmp}/m2ports.$$; mkdir -p $W; trap 'rm -rf $W' EXIT
$C -O1 -g -Wall -Wextra -Wno-unused-parameter -I../../runtime \
    harness.c ../../runtime/skip_text.c ../../runtime/gathering_spots.c \
    ../../runtime/canvass_exchange.c -o $W/harness
cd $W && $W/harness
