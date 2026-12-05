#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ChordBoy contributors
# Native simulation / PNG capture; no MIDI backend or device access.
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
/usr/bin/cc -O2 -ffp-contract=off -std=gnu99 -w -Ibuild/gen -Ifirmware/src -Ifirmware/chordboy \
    web/emu/chordboy_web.c -lm -o build/chordboy-host
out=${1:-build/chordboy-screen.png}
build/chordboy-host --ppm build/chordboy-screen.ppm
python3 - "$out" <<'PY'
import sys
from PIL import Image
Image.open('build/chordboy-screen.ppm').save(sys.argv[1])
print(sys.argv[1])
PY
