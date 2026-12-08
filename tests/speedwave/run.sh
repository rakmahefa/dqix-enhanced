#!/bin/sh
# The M5 ports' proof harness (runtime/fast_forward.c, frame_rate.c): what
# each wrap reads and writes and when, off versus on, the scene the cap
# holds in, the speed settings, the slow-motion gate, and the measured cost
# of one pass. Run by tests/packaging/test_ports.py (and so by `make test`
# and CI).
set -e
cd "$(dirname "$0")"
C=${CC:-cc}
W=${TMPDIR:-/tmp}/m5ports.$$; mkdir -p $W; trap 'rm -rf $W' EXIT
$C -O1 -g -Wall -Wextra -Wno-unused-parameter -I../../runtime \
    harness.c ../../runtime/fast_forward.c ../../runtime/frame_rate.c -lm -o $W/harness
cd $W && $W/harness
