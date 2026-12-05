#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ChordBoy contributors
# Kidboy host checks (the file name is inherited from the ChordBoy app slot).
# No MIDI backend, no device: fake stores/backends and the simulated LCD only.
set -eu
cd "$(dirname "$0")/.."
mkdir -p build build/gen
[ -f build/gen/felucca_tables.h ] || {
    for g in "gen_tables.py build/gen/felucca_tables.h" "gen_fm6_patches.py build/gen/felucca_fm6.h" \
             "gen_samples.py build/gen/felucca_samples.h" "gen_ui_palettes.py build/gen/ui_palettes.h" \
             "gen_aa_keycaps.py build/gen/ui_keycaps.h"; do
        # shellcheck disable=SC2086
        python3 tools/$g
    done
}
python3 tools/gen_aa_font.py build/gen/ui_fonts.h --preset inter-tight >/dev/null
python3 tools/pixelart.py build --check
/usr/bin/cc -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=undefined \
    tests/chordboy_input_test.c -o build/kidboy-input-test
UBSAN_OPTIONS=halt_on_error=1 build/kidboy-input-test
# Felucca fixed-point DSP intentionally uses signed shifts/wrapping, as in its host runner.
/usr/bin/cc -O1 -ffp-contract=off -fwrapv -w -std=gnu11 -fsanitize=undefined -fno-sanitize=shift \
    -Ibuild/gen -Ifirmware/src -Ifirmware/chordboy tests/kid_app_test.c -lm -o build/kidboy-app-test
UBSAN_OPTIONS=halt_on_error=1 build/kidboy-app-test
sh tools/kid_songs_tests.sh
sh tools/kid_drums_tests.sh
sh tools/kid_speech_tests.sh
sh tools/kid_screens_tests.sh
python3 tests/chordboy_identity_test.py
python3 tests/kidboy_backup_test.py

if command -v emcc >/dev/null 2>&1; then
    sh web/emu/build.sh --app chordboy
    node tools/chordboy_capture.mjs build/kid/scenario/final.png tests/kid_emu_scenario.json
    node tools/chordboy_capture.mjs build/kid/toddler/final.png tests/kid_toddler_scenario.json
fi
