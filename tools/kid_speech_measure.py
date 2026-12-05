#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ChordBoy contributors
"""Kid Mode speech budget + listening A/B (task 2498, design measurement only).

Decodes the Little Racers letter/number clips (ElevenLabs free plan, non-commercial,
credit retained: see docs/KID-MODE.md and docs/PROVENANCE.md), trims edge silence the way
docs/KID-MODE.md specifies, encodes mono IMA ADPCM with tools/sampleio.py (the engine's
codec), decodes it again and upsamples to the 44.1 kHz DAC rate with the same linear
interpolation the planned firmware mixer uses. Prints the byte budget per rate and writes
WAVs to build/kid-speech/:

  speech-8000.wav, speech-11025.wav   every clip, codec + firmware upsampler, 0.25 s apart
  speech-ab.wav                       per clip: 8 kHz, then 11.025 kHz (listening A/B)

Needs ffmpeg. Never touches a device. tools/gen_speech.py (Kid Mode speech task) replaces
this script's encoder with the real store generator; keep the trim rule identical.

  kid_speech_measure.py [--src ~/code/little-racers/public/audio] [--out build/kid-speech]
"""
import argparse
import array
import os
import struct
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import sampleio  # noqa: E402

NAMES = [chr(c) for c in range(65, 91)] + [str(i) for i in range(11)] + ["cheer"]
TRIM_DB = -38.0          # edge threshold relative to the clip's peak
PRE_S, POST_S = 0.008, 0.030
CHEER_MAX_S = 1.6
DAC = 44100


def decode(src, name, sr):
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", str(src / f"{name}.mp3"), "-ac", "1", "-ar", str(sr),
                          "-f", "s16le", "-"], capture_output=True, check=True).stdout
    return list(array.array("h", raw))


def trim(x, sr, name):
    pk = max(abs(v) for v in x)
    thr = pk * 10 ** (TRIM_DB / 20)
    i = next(i for i, v in enumerate(x) if abs(v) > thr)
    j = len(x) - next(i for i, v in enumerate(reversed(x)) if abs(v) > thr)
    x = x[max(0, i - int(PRE_S * sr)):min(len(x), j + int(POST_S * sr))]
    if name == "cheer":
        x = x[:int(CHEER_MAX_S * sr)]
        fade = int(0.15 * sr)
        for k in range(fade):
            x[-fade + k] = int(x[-fade + k] * (fade - k) / fade)
    return x


def ima_decode(b, n):
    pred, idx, out = 0, 0, []
    for k in range(n):
        code = (b[k >> 1] >> (4 * (k & 1))) & 15
        step = sampleio.IMA_STEP[idx]
        vd = step >> 3
        if code & 4:
            vd += step
        if code & 2:
            vd += step >> 1
        if code & 1:
            vd += step >> 2
        pred = max(-32768, min(32767, pred - vd if code & 8 else pred + vd))
        idx = max(0, min(88, idx + sampleio.IMA_IDX[code & 7]))
        out.append(pred)
    return out


def upsample(x, sr):
    """firmware mixer: Q16 phase, linear interpolation, no reconstruction filter"""
    inc, ph, out = (sr << 16) // DAC, 0, []
    while (ph >> 16) + 1 < len(x):
        i, f = ph >> 16, ph & 0xFFFF
        out.append((x[i] * (65536 - f) + x[i + 1] * f) >> 16)
        ph += inc
    return out


def wav(path, x):
    data = array.array("h", [max(-32768, min(32767, v)) for v in x]).tobytes()
    path.write_bytes(b"RIFF" + struct.pack("<I", 36 + len(data)) + b"WAVEfmt " +
                     struct.pack("<IHHIIHH", 16, 1, 1, DAC, DAC * 2, 2, 16) + b"data" +
                     struct.pack("<I", len(data)) + data)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--src", default=os.path.expanduser("~/code/little-racers/public/audio"))
    ap.add_argument("--out", default=str(Path(__file__).resolve().parents[1] / "build" / "kid-speech"))
    a = ap.parse_args()
    src, out = Path(a.src), Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    gap = [0] * (DAC // 4)
    rendered = {}
    for sr in (8000, 11025):
        total, dur, longest, seq = 0, 0.0, ("", 0.0), []
        rendered[sr] = {}
        for name in NAMES:
            x = trim(decode(src, name, sr), sr, name)
            b, _ = sampleio.ima_encode(x, 0)
            total += len(b)
            dur += len(x) / sr
            if name != "cheer" and len(x) / sr > longest[1]:
                longest = (name, len(x) / sr)
            y = upsample(ima_decode(b, len(x)), sr)
            rendered[sr][name] = y
            seq += y + gap
        wav(out / f"speech-{sr}.wav", seq)
        table = 8 * len(NAMES)
        print(f"{sr} Hz: {len(NAMES)} clips, {dur:.2f} s, ADPCM {total} B + table {table} B = {total + table} B; "
              f"longest word clip {longest[0]} {longest[1]:.3f} s")
    ab = []
    for name in NAMES:
        ab += rendered[8000][name] + gap + rendered[11025][name] + gap + gap
    wav(out / "speech-ab.wav", ab)
    print(f"wrote {out}/speech-8000.wav, speech-11025.wav, speech-ab.wav")


if __name__ == "__main__":
    main()
