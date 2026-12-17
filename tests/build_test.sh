#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kevin Sint
# The build's results, checked: tests/build_test.sh
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
"$ROOT/scripts/build.sh"
sha() { shasum -a 256 "$1" | cut -d' ' -f1; }
fail() { echo "FAIL: $1" >&2; exit 1; }
# the update loader: byte for byte what fm1-base c8e0599 built from felucca-bsp 18eadad.
# A new felucca-bsp commit may change it: then check the new loader on an FM-1 and pin its hash here
[ "$(sha "$ROOT/build/loader/ota.bin")" = 127dd8e5f944a19f52a68ee04a9658edeb65031f1617a42fad4ee54998787f87 ] ||
    fail "ota.bin is not the pinned update loader"
grep -qa FELUCCA-LOADER-1 "$ROOT/build/loader/ota.bin" || fail "ota.bin has no loader marker"
# every package is the same size: head + app slot + loader + SDK files
[ "$(wc -c < "$ROOT/build/sint_fm1_bourdon.fwsc" | tr -d ' ')" = 616003 ] || fail "package size"
# the identity the installer checks after the install, and the USB name
grep -qa FM-1_2090041 "$ROOT/build/app/app.bin" || fail "app.bin has no identity"
grep -qa SINT_BOURDON "$ROOT/build/app/app.bin" || fail "app.bin has no name"
# the first core's render runs from RAM (app/audio.c, app/app.ld): the engine's entries and its sides are in .ram_text. The second core's side is the flash's copy
# (side_one in app/main.c): the two cores must not run the same code in RAM at the same time
for name in audio_render audio_side drone_play_side; do
    grep -q "\.ram_text.* $name\$" "$ROOT/build/app/symbols.txt" || fail "$name is not in RAM"
done
grep -q " \.text.* side_one\$" "$ROOT/build/app/symbols.txt" || fail "the second core's side is not in the flash"
echo "build_test: ok"
