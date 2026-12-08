#!/bin/sh
# The Journal's proof (runtime/journal.c): a crafted save image, a crafted ROM
# image and a scripted window, all without the game. run by
# tests/packaging/test_journal.py (and so by `make test` and CI).
set -e
cd "$(dirname "$0")"
C=${CC:-cc}
W=${TMPDIR:-/tmp}/journal.$$; mkdir -p $W; trap 'rm -rf $W' EXIT
$C -O1 -g -Wall -Wextra -Wno-unused-parameter -I../../runtime \
    harness.c ../../runtime/journal.c -o $W/harness
$W/harness
