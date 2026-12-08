#!/bin/sh
# The M4 port's proof harness (runtime/camera_zoom.c): what each of the
# three wraps writes and when, off versus on and at the untouched distance,
# the scene gates, the eased distance, the fog resample's invariant, and
# the measured cost of one pass. Run by tests/packaging/test_ports.py
# (and so by `make test` and CI).
set -e
cd "$(dirname "$0")"
C=${CC:-cc}
W=${TMPDIR:-/tmp}/m4port.$$; mkdir -p $W; trap 'rm -rf $W' EXIT
$C -O1 -g -Wall -Wextra -Wno-unused-parameter -I../../runtime \
    harness.c ../../runtime/camera_zoom.c -lm -o $W/harness
cd $W && $W/harness
