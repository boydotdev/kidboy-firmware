#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ChordBoy contributors
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/kid/songs
python3 tools/gen_songs.py --check
python3 tests/kid_songs_generator_test.py
/usr/bin/cc -O1 -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=undefined \
    tests/kid_songs_test.c firmware/chordboy/kid_songs.c -o build/kid-songs-test
UBSAN_OPTIONS=halt_on_error=1 build/kid-songs-test
if [ "${1:-}" != "--unit-only" ]; then
    /usr/bin/cc -O1 -ffp-contract=off -fwrapv -w -std=gnu11 -fsanitize=undefined -fno-sanitize=shift \
        -Ibuild/gen -Ifirmware/src -Ifirmware/chordboy tests/kid_songs_render_test.c -lm -o build/kid-songs-render-test
    UBSAN_OPTIONS=halt_on_error=1 build/kid-songs-render-test
    python3 tests/kid_songs_audio_test.py
fi
