#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ChordBoy contributors
"""Numbers 11..25 for NUMBERS (task 2540): the built-in speech table.

Step 1 (--mix, offline, FFmpeg): the four retained ElevenLabs takes in
assets/speech/numbers/ (Jessica, Laura, Sarah, Liam; eleven_multilingual_v2;
requests and character alignments kept next to them) become one chorus clip per
number, assets/speech/source/11.mp3 .. 25.mp3, with the exact Little Racers
letter/number recipe (scripts/build_audio.py: trim at the alignment, pitch up,
shared length, four-voice stereo mix, -20 LUFS / -3 dBTP).

Step 2 (default / --check): gen_speech.py's decode, trim and IMA encoder turn
those MP3s into firmware/chordboy/kid_speech_numbers.h, a const table compiled
into the application (the external CBSP bank has only ~12 KB spare; the app slot
has >200 KB). --check rejects drift. No network, credentials or device access.
"""
import argparse
import json
import re
import statistics
import subprocess
import tempfile
from pathlib import Path

import gen_speech as gs
import sampleio

ROOT = Path(__file__).resolve().parents[1]
TAKES = ROOT / 'assets/speech/numbers'
SRC = ROOT / 'assets/speech/source'
OUTPUT = ROOT / 'firmware/chordboy/kid_speech_numbers.h'
NUMBERS = list(range(11, 26))
# Little Racers scripts/build_audio.py CAST: name, pitch, delay ms, left, right.
CAST = [('Jessica', 1.18, 0, 0.60, 0.40), ('Laura', 1.12, 22, 0.35, 0.65),
        ('Sarah', 1.22, 39, 0.65, 0.35), ('Liam', 1.42, 12, 0.40, 0.60)]
CAP = 65536


def ff(*args):
    r = subprocess.run(['ffmpeg', '-hide_banner', '-y', *map(str, args)], capture_output=True, text=True)
    if r.returncode:
        raise RuntimeError(r.stderr)
    return r


def duration(path):
    return float(subprocess.check_output(['ffprobe', '-v', 'error', '-show_entries', 'format=duration',
                                          '-of', 'csv=p=0', str(path)]))


def normalize(source, dest, target=-20):
    r = ff('-i', source, '-af', f'loudnorm=I={target}:TP=-3:LRA=7:print_format=json', '-f', 'null', '-')
    m = json.loads(re.search(r'\{\s*"input_i".*?\}', r.stderr, re.S).group())
    filt = (f'loudnorm=I={target}:TP=-3:LRA=7:measured_I={m["input_i"]}:measured_TP={m["input_tp"]}:'
            f'measured_LRA={m["input_lra"]}:measured_thresh={m["input_thresh"]}:offset={m["target_offset"]}:linear=true')
    ff('-i', source, '-af', filt, '-ar', '44100', '-ac', '2', '-codec:a', 'libmp3lame', '-b:a', '128k',
       '-map_metadata', '-1', dest)


def mix():
    with tempfile.TemporaryDirectory(prefix='kid-numbers-') as folder:
        temp, segments = Path(folder), {}
        for name, pitch, *_ in CAST:
            a = json.loads((TAKES / f'{name}-alignment.json').read_text())['alignment']
            text = ''.join(a['characters'])
            words = list(re.finditer(r'[^.]+\.', text))
            assert len(words) == len(NUMBERS), (name, len(words))
            segments[name] = []
            for n, word in zip(NUMBERS, words):
                first = word.start()
                while text[first].isspace():
                    first += 1
                last = word.end() - 2
                start = max(0, a['character_start_times_seconds'][first] - 0.025)
                end = a['character_end_times_seconds'][last] + 0.045
                nxt = a['character_start_times_seconds'][word.end()] if word.end() < len(text) else end + 0.1
                end = min(end, nxt)
                dest = temp / f'{name}-{n}.wav'
                trim = 'silenceremove=start_periods=1:start_duration=0.005:start_threshold=-46dB:start_silence=0.025'
                ff('-i', TAKES / f'{name}.mp3', '-af',
                   f'atrim=start={start}:end={end},asetpts=PTS-STARTPTS,{trim},areverse,{trim},areverse,'
                   f'asetrate=44100*{pitch},aresample=44100,atempo={1/pitch},afade=t=in:d=0.005', '-ac', '1', dest)
                segments[name].append((dest, duration(dest)))
        for index, n in enumerate(NUMBERS):
            goal = max(0.32, statistics.median(segments[c][index][1] for c, *_ in CAST))
            inputs, filters = [], []
            for j, (name, pitch, delay, left, right) in enumerate(CAST):
                path, length = segments[name][index]
                inputs += ['-i', path]
                tempo = max(0.75, min(1.33, length / goal))
                filters.append(f'[{j}:a]atempo={tempo},apad=pad_dur=0.05,afade=t=out:st={length/tempo}:d=0.04,'
                               f'pan=stereo|c0={left}*c0|c1={right}*c0,adelay={delay}:all=1[v{j}]')
            filters.append(''.join(f'[v{j}]' for j in range(4)) + 'amix=inputs=4:normalize=1,highpass=f=95,'
                           'lowpass=f=10500,adelay=60:all=1,apad=pad_dur=0.22[mix]')
            mixed = temp / f'{n}.wav'
            ff(*inputs, '-filter_complex', ';'.join(filters), '-map', '[mix]', mixed)
            normalize(mixed, SRC / f'{n}.mp3')
            print('mixed', n, flush=True)


def header():
    data, table = bytearray(), []
    for n in NUMBERS:
        x = gs.trim(gs.decode(SRC, str(n)), gs.RATE, str(n))
        encoded, _ = sampleio.ima_encode(x, 0)
        table.append((len(data), len(x)))
        data += encoded
    if len(data) > CAP:
        raise ValueError(f'number clips {len(data)} B exceed {CAP}')
    lines = ['/* SPDX-License-Identifier: GPL-3.0-only',
             ' * Copyright (C) 2026 ChordBoy contributors',
             ' * Generated by tools/gen_speech_numbers.py from assets/speech/source/11..25.mp3',
             ' * (ElevenLabs voices, non-commercial with attribution: assets/speech/ATTRIBUTION.txt).',
             ' * 11,025 Hz mono IMA ADPCM, low nibble first, zero state; { byte offset, samples }. */',
             f'#define CB_SPEECH_NUMBER_BYTES {len(data)}u',
             f'static const uint32_t cb_sp_numbers[{len(NUMBERS)}][2] = {{']
    lines += [f'    {{{o}u, {s}u}}, /* {n} */' for (o, s), n in zip(table, NUMBERS)]
    lines += ['};', 'static const uint8_t cb_sp_number_data[] = {']
    lines += ['    ' + ','.join(f'0x{v:02x}' for v in data[i:i+24]) + ',' for i in range(0, len(data), 24)]
    lines += ['};', '']
    for (o, s), n in zip(table, NUMBERS):
        print(f'{n:2} {s:5} samples {(s+1)//2:5} B')
    return '\n'.join(lines), len(data)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--mix', action='store_true', help='rebuild 11..25.mp3 from the retained takes first')
    ap.add_argument('--check', action='store_true')
    a = ap.parse_args()
    if a.mix:
        mix()
    text, size = header()
    if a.check:
        if not OUTPUT.exists() or OUTPUT.read_text() != text:
            ap.error('kid_speech_numbers.h is stale; run tools/gen_speech_numbers.py')
    else:
        OUTPUT.write_text(text)
    print(f'{len(NUMBERS)} number clips: {size} B ADPCM + {len(NUMBERS)*8} B table, cap {CAP}')


if __name__ == '__main__':
    main()
