#!/bin/sh
# The game's thread switch on its own (runtime/coro.h): a coroutine's
# callee-saved state across a thousand switches, and switching from
# inside nested calls (no stack drift). The Android CI job builds the
# same harness for aarch64 with the NDK and runs it under qemu-aarch64,
# so the arm switch is proven without a device.
set -e
cd "$(dirname "$0")"
C=${CC:-cc}
W=${TMPDIR:-/tmp}/m7coro.$$; mkdir -p $W; trap 'rm -rf $W' EXIT
$C -O1 -g -Wall -Wextra -I../../runtime harness.c -o $W/harness
cd $W && $W/harness
