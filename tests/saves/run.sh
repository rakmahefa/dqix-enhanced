#!/bin/sh
# Safer saves' proof (runtime/safe_save.c): the atomic write, the rolling
# copies and their rotation, the autosave's quiet rule, and the measured
# cost. Run by tests/packaging/test_saves.py (and so by `make test` and CI).
set -e
cd "$(dirname "$0")"
C=${CC:-cc}
W=${TMPDIR:-/tmp}/saves.$$; mkdir -p $W; trap 'rm -rf $W' EXIT
$C -O1 -g -Wall -Wextra -Wno-unused-parameter -I../../runtime \
    harness.c ../../runtime/safe_save.c -o $W/harness
cd $W && $W/harness
