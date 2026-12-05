#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ChordBoy contributors
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/kid-speech
python3 tools/gen_speech.py --check
PYTHONPATH=tools python3 tools/gen_speech_numbers.py --check
python3 - <<'PY'
import struct, sys
from pathlib import Path
sys.path.insert(0, 'tools')
from gen_speech import ima_decode, validate
bank=Path('assets/speech/speech.cbsp').read_bytes()
count,_,_=validate(bank)
for i in range(count):
    off,n=struct.unpack_from('<II',bank,24+8*i)
    x=ima_decode(bank[4096+off:],n)
    Path(f'build/kid-speech/ref-{i}.pcm').write_bytes(struct.pack(f'<{n}h',*x))
PY
/usr/bin/cc -O1 -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=undefined tests/kid_speech_test.c -o build/kid-speech/test
UBSAN_OPTIONS=halt_on_error=1 build/kid-speech/test
python3 tests/kid_speech_upload_test.py
/usr/bin/cc -O1 -std=gnu11 -w -fwrapv -ffp-contract=off -fsanitize=undefined -fno-sanitize=shift \
    -DSPEECH_DSP -Ibuild/gen -Ifirmware/src -Ifirmware/chordboy tests/kid_speech_test.c -lm -o build/kid-speech/dsp
UBSAN_OPTIONS=halt_on_error=1 build/kid-speech/dsp
python3 - <<'PY'
import wave
from pathlib import Path
for name in ('speech-demo','speech-all'):
    with wave.open(f'build/kid-speech/{name}.wav','wb') as f:
        f.setparams((2,2,44100,0,'NONE','not compressed'))
        f.writeframes(Path(f'build/kid-speech/{name}.raw').read_bytes())
PY
