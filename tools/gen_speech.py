#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ChordBoy contributors
"""Reproduce the external CBSP v1 speech bank; no network or device access.

Source MP3s are committed byte-for-byte. FFmpeg mixes to mono/resamples; the
already -20 LUFS sources retain their level. Trim at -38 dB relative to peak,
keep 8 ms onset/30 ms tail, shorten cheer to 1.6 s with a 150 ms fade.
"""
import argparse
import hashlib
import json
import struct
import subprocess
import sys
import zlib
from pathlib import Path

import sampleio

ROOT = Path(__file__).resolve().parents[1]
NAMES = list('ABCDEFGHIJKLMNOPQRSTUVWXYZ') + list(map(str, range(11))) + ['cheer']
RATE, DATA_MAX, DATA_OFF, SLOT_SIZE = 11025, 102400, 4096, 0x1A000


def decode(src, name, sr=RATE):
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', str(src / (name + '.mp3')),
                          '-ac', '1', '-ar', str(sr), '-f', 's16le', '-'],
                         check=True, capture_output=True).stdout
    return list(struct.unpack('<%dh' % (len(raw)//2), raw))


def trim(x, sr, name):
    peak = max(map(abs, x), default=0)
    if not peak:
        raise ValueError(f'{name}: silent source')
    threshold = peak * 10 ** (-38 / 20)
    start = next(i for i, v in enumerate(x) if abs(v) > threshold)
    end = len(x) - next(i for i, v in enumerate(reversed(x)) if abs(v) > threshold)
    x = x[max(0, start-int(.008*sr)):min(len(x), end+int(.030*sr))]
    if name == 'cheer':
        x = x[:int(1.6*sr)]
        fade = min(len(x), int(.15*sr))
        for i in range(fade):
            x[-fade+i] = int(x[-fade+i] * (fade-i) / fade)
    return x


def ima_decode(data, count):
    pred, idx, out = 0, 0, []
    for i in range(count):
        code = (data[i//2] >> (4*(i & 1))) & 15
        step = sampleio.IMA_STEP[idx]
        delta = (step >> 3) + (step if code & 4 else 0) + (step >> 1 if code & 2 else 0) + (step >> 2 if code & 1 else 0)
        pred = max(-32768, min(32767, pred-delta if code & 8 else pred+delta))
        idx = max(0, min(88, idx+sampleio.IMA_IDX[code & 7]))
        out.append(pred)
    return out


def validate(bank):
    if len(bank) < DATA_OFF or bank[:4] != b'CBSP':
        raise ValueError('not CBSP')
    version, count, rate, size, crc, reserved = struct.unpack_from('<HHIIII', bank, 4)
    hsize = 24+8*count
    if version != 1 or not 1 <= count <= 64 or rate != RATE or reserved or not 1 <= size <= DATA_MAX:
        raise ValueError('invalid CBSP fields')
    if len(bank) != DATA_OFF+size or zlib.crc32(bank[:hsize]) != struct.unpack_from('<I', bank, hsize)[0]:
        raise ValueError('invalid CBSP size/header CRC')
    if zlib.crc32(bank[DATA_OFF:]) != crc or bank[0x6000:0x6004] == b'FSMP':
        raise ValueError('invalid CBSP data CRC/FSMP guard')
    previous = 0
    for i in range(count):
        offset, samples = struct.unpack_from('<II', bank, 24+8*i)
        length = (samples+1)//2
        if samples < 2 or offset < previous or offset > size or length > size-offset:
            raise ValueError('invalid CBSP clip extent')
        previous = offset+length
    return count, size, crc


def pack(clips):
    data, table = bytearray(), bytearray()
    for name, x in clips:
        encoded, _ = sampleio.ima_encode(x, 0)
        # Absolute flash 0xC8000 is slot-relative 0x6000 / data-relative 0x5000.
        candidate = data + encoded
        while candidate[0x5000:0x5004] == b'FSMP':
            data.append(0)
            candidate = data + encoded
        table += struct.pack('<II', len(data), len(x))
        data += encoded
    if len(data) > DATA_MAX:
        raise ValueError('speech exceeds 102400-byte data allowance')
    header = b'CBSP' + struct.pack('<HHIIII', 1, len(clips), RATE, len(data), zlib.crc32(data), 0) + table
    bank = (header+struct.pack('<I', zlib.crc32(header))).ljust(DATA_OFF, b'\xff')+data
    validate(bank)
    return bank


def generate(src, out, check=False, rebuild=False):
    files = {name+'.mp3': hashlib.sha256((src/(name+'.mp3')).read_bytes()).hexdigest() for name in NAMES}
    ffmpeg = subprocess.run(['ffmpeg', '-version'], capture_output=True, check=True, text=True).stdout.splitlines()[0]
    key = hashlib.sha256((json.dumps(files, sort_keys=True)+ffmpeg+repr(sys.version_info[:2])).encode()
                         + Path(__file__).read_bytes()+Path(sampleio.__file__).read_bytes()).hexdigest()
    cache = ROOT/'build/gen_speech.cache'
    cache_blob = ROOT/'build/gen_speech.cbsp'
    cached = not rebuild and cache.exists() and cache.read_text() == key and cache_blob.exists()
    if cached:
        bank = cache_blob.read_bytes()
    else:
        bank = pack([(name, trim(decode(src, name), RATE, name)) for name in NAMES])
    count, size, crc = validate(bank)
    manifest = {'format': 1, 'rate': RATE, 'source_sha256': files,
                'data_bytes': size, 'data_crc32': f'{crc:08x}', 'clips': []}
    outputs = {'speech.cbsp': bank}
    for i, name in enumerate(NAMES):
        off, samples = struct.unpack_from('<II', bank, 24+8*i)
        length = (samples+1)//2
        encoded = bank[DATA_OFF+off:DATA_OFF+off+length]
        outputs[name+'.ima'] = encoded
        manifest['clips'].append({'id': i, 'name': name, 'offset': off, 'samples': samples, 'bytes': length,
                                  'sha256': hashlib.sha256(encoded).hexdigest()})
        print(f'{i:2} {name:5} {samples:5} samples {length:5} B')
    outputs['manifest.json'] = (json.dumps(manifest, indent=2)+'\n').encode()
    if check:
        for name, value in outputs.items():
            if not (out/name).exists() or (out/name).read_bytes() != value:
                raise ValueError(f'{out/name}: generated asset drift')
    else:
        out.mkdir(parents=True, exist_ok=True)
        for name, value in outputs.items():
            (out/name).write_bytes(value)
    cache.parent.mkdir(parents=True, exist_ok=True)
    cache.write_text(key)
    cache_blob.write_bytes(bank)
    print(f'{count} clips: ADPCM {size} + table {count*8} = {size+count*8} B; '
          f'data allowance {DATA_MAX}, spare {DATA_MAX-size}; image {len(bank)} B; CRC {crc:08x}'
          + (' (cached)' if cached else ''))
    return manifest


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--src', type=Path, default=ROOT/'assets/speech/source')
    ap.add_argument('--out', type=Path, default=ROOT/'assets/speech')
    ap.add_argument('--check', action='store_true')
    ap.add_argument('--rebuild', action='store_true', help='ignore the content-addressed conversion cache')
    a = ap.parse_args()
    generate(a.src, a.out, a.check, a.rebuild)


if __name__ == '__main__':
    main()
