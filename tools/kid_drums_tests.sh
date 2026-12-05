#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ChordBoy contributors
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/kid
# Generated DSP headers come from tools/remote_build.sh or tests/run_tests.sh.
/usr/bin/cc -O1 -ffp-contract=off -fwrapv -w -std=gnu11 \
    -fsanitize=undefined -fno-sanitize=shift -Ibuild/gen -Ifirmware/src \
    -Ifirmware/chordboy tests/kid_drums_test.c -lm -o build/kid/drums-test
UBSAN_OPTIONS=halt_on_error=1 build/kid/drums-test build/kid/drums.wav
# Match tests/regress.c's unsanitized -O2, kernel instruction-counter method.
/usr/bin/cc -O2 -ffp-contract=off -fwrapv -w -std=gnu11 \
    -Ibuild/gen -Ifirmware/src -Ifirmware/chordboy tests/kid_drums_test.c \
    -lm -o build/kid/drums-cpu
build/kid/drums-cpu --cpu
