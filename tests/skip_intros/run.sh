#!/bin/sh
# Skip intros' proof harness (runtime/skip_intros.c): what the wrap writes
# and when, off versus on, and the measured cost of one pass. Run by
# tests/packaging/test_ports.py (and so by `make test` and CI).
set -e
cd "$(dirname "$0")"
C=${CC:-cc}
W=${TMPDIR:-/tmp}/skipintros.$$; mkdir -p $W; trap 'rm -rf $W' EXIT
$C -O1 -g -Wall -Wextra -Wno-unused-parameter -I../../runtime \
    harness.c ../../runtime/skip_intros.c -o $W/harness
cd $W && $W/harness
