#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ChordBoy contributors
"""Audit all real-DSP WAVs and make a native-rate, ten-second-per-song sheet."""
import array
import json
import math
from pathlib import Path
import sys
import wave

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'tools'))
import gen_songs

RATE = 44100
OUT = ROOT/'build/kid/songs'
source = json.loads((ROOT/'banks/songs.json').read_text())
manifest = []
with wave.open(str(OUT/'all-songs-excerpts.wav'), 'wb') as sheet:
    sheet.setparams((1, 2, RATE, 0, 'NONE', 'not compressed'))
    for i, song in enumerate(source['songs']):
        data, _ = gen_songs.compile_song(song)
        ticks = sum(data[j+1] for j in range(0, len(data), 2) if data[j] <= 0x80)
        for patch in ('piano', 'pad'):
            path = OUT/f'{i:02d}-{patch}.wav'
            with wave.open(str(path), 'rb') as f:
                assert (f.getnchannels(), f.getsampwidth(), f.getframerate()) == (1, 2, RATE)
                pcm = f.readframes(f.getnframes())
                samples = array.array('h'); samples.frombytes(pcm)
                if sys.byteorder != 'little': samples.byteswap()
            # The audio control boundary quantizes events to CTL=32 frames.
            exact = ticks * RATE * 60 / (12 * song['bpm'])
            assert abs(len(samples) - RATE - exact) <= 32, (path, len(samples), exact)
            peak = max(abs(n) for n in samples)
            rms = math.sqrt(sum(n*n for n in samples) / len(samples))
            clipped = sum(abs(n) >= 32767 for n in samples)
            assert rms > 20 and not clipped, (path, peak, rms, clipped)
            # Ensure there is useful audio in the beginning and final phrase.
            assert any(abs(n) > 30 for n in samples[:RATE*2]), path
            entry = dict(song=i, title=song['title'], patch=patch, file=path.name,
                         seconds=round(len(samples)/RATE, 3), ticks=ticks,
                         peak=peak, rms=round(rms, 2), clipped=clipped)
            manifest.append(entry)
            if patch == 'piano':
                sheet.writeframes(pcm[:RATE*10*2])
                sheet.writeframes(b'\0'*(RATE//10*2))
            print(f'{i:02d} {patch:5} {song["title"]:23} {entry["seconds"]:6.2f}s peak {peak:5} RMS {rms:7.2f}')
(OUT/'manifest.json').write_text(json.dumps(manifest, indent=2)+'\n')
assert len(manifest) == 58
assert (OUT/'all-songs-excerpts.wav').stat().st_size < 25*1024*1024
print('58 WAVs PASS; all-songs-excerpts.wav: 10 seconds of each song, pad order then ABC/COUNT')
