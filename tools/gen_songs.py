#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ChordBoy contributors
"""Compile banks/songs.json; --check rejects generated-table drift. No dependencies."""
import argparse
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT / 'firmware/chordboy/kid_songs_data.h'
CAP = 6144
PC = {'C': 0, 'D': 2, 'E': 4, 'F': 5, 'G': 7, 'A': 9, 'B': 11}
NAMES = ('C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B')
MOD = {'': 0, 'm': 1, '7': 2, 'maj7': 4, 'm7': 3}
METERS = {'4/4': 48, '3/4': 36, '6/8': 36, '2/4': 24}


def need(ok, message):
    if not ok:
        raise ValueError(message)


def duration(denom=None, dot='', triplet=''):
    need(denom is None or denom in ('1', '2', '4', '8', '16'), 'bad duration')
    n = (48 // int(denom or 4)) * (3 if dot else 2) * (2 if triplet else 3)
    need(n % 6 == 0, 'duration is not an integer tick')
    return n // 6


def pitch(name, accidental=''):
    return (PC[name] + (1 if accidental == '#' else -1 if accidental == 'b' else 0)) % 12


def clip(value):
    if re.fullmatch('[A-Z]', value):
        return ord(value) - 65
    if value == 'cheer':
        return 37
    need(value.isdecimal() and 0 <= int(value) <= 25, 'bad speech clip')
    return 26 + int(value) if int(value) <= 10 else 38 + int(value) - 11  # 11..25: built-in (speech.h)


def parse_melody(text):
    """Return [(time, opcode, arg)] and checked bar lengths."""
    need(isinstance(text, str) and text.strip(), 'empty melody')
    events, lengths = [], []
    now = bar_start = 0
    for token in text.split():
        if token == '|':
            need(now > bar_start, 'empty melody bar')
            lengths.append(now - bar_start)
            bar_start = now
            continue
        m = re.fullmatch(r'\{(say|show):([^}]+)\}', token)
        if m:
            kind, value = m.groups()
            if kind == 'say':
                op, arg = 0x82, clip(value)
            elif re.fullmatch('[A-Z]', value):
                op, arg = 0x83, ord(value)
            else:
                need(re.fullmatch(r'#(?:[0-9]|1[0-9]|2[0-5])', value), 'bad show value')
                op, arg = 0x83, int(value[1:])
            events.append((now, op, arg))
            continue
        m = re.fullmatch(r'(?:([A-G])([#b]?)([0-8])|(r))(?:/(1|2|4|8|16))?(\.?)(t?)', token)
        need(m is not None, f'bad melody token {token}')
        name, acc, octv, rest, denom, dot, triplet = m.groups()
        note = 0x80 if rest else 12 * (int(octv) + 1) + PC[name] + (1 if acc == '#' else -1 if acc == 'b' else 0)
        need(rest or 55 <= note <= 84, f'pitch outside G3..C6: {token}')
        ticks = duration(denom, dot, triplet)
        events.append((now, note, ticks))
        now += ticks
    if now > bar_start:
        lengths.append(now - bar_start)
    need(lengths, 'no timed melody')
    return events, lengths


def parse_chords(text, lengths):
    bars = text.split('|')
    need(len(bars) == len(lengths), 'chord/melody bar count differs')
    events, now = [], 0
    for bar, length in zip(bars, lengths):
        tokens = bar.split()
        need(tokens, 'empty chord bar')
        explicit = any('/' in t for t in tokens)
        need(explicit or length % len(tokens) == 0, 'uneven chord division')
        used = 0
        for token in tokens:
            m = re.fullmatch(r'(?:(-)|([A-G])([#b]?)(maj7|m7|m|7)?)(?:/(1|2|4|8|16)(\.?)(t?))?', token)
            need(m is not None, f'bad chord token {token}')
            rest, root, acc, quality, denom, dot, triplet = m.groups()
            need(not explicit or denom is not None, 'mixed explicit/implicit chord durations')
            ticks = duration(denom, dot, triplet) if explicit else length // len(tokens)
            arg = 255 if rest else pitch(root, acc) | MOD[quality or ''] << 4
            events.append((now + used, 0x81, arg))
            used += ticks
        need(used == length, f'chord duration {used} != bar {length}')
        now += length
    return events


def canonical(data, meter, pickup):
    """Lossless stream -> readable melody/chords; checks split notes and all opcodes."""
    melody, chord_events, now, marks = [], [], 0, []
    total = sum(data[i+1] for i in range(0, len(data), 2) if data[i] <= 0x80)
    boundary = pickup or meter
    while boundary < total:
        marks.append(boundary)
        boundary += meter
    # All durations are exactly representable; splitting at chord events/barlines
    # can require several tokens. Greedy canonical spelling is deterministic.
    spell = {}
    for d in (1, 2, 4, 8, 16):
        for dot, tri in (('', ''), ('.', ''), ('', 't'), ('.', 't')):
            try:
                n = duration(str(d), dot, tri)
                spell.setdefault(n, f'/{d}{dot}{tri}')
            except ValueError:
                pass
    def timed(note, ticks):
        nonlocal now
        while ticks:
            limit = min([ticks] + [b-now for b in marks if b > now])
            n = max(d for d in spell if d <= limit)
            name = 'r' if note == 0x80 else f'{NAMES[note%12]}{note//12-1}'
            melody.append(name + spell[n])
            now += n
            ticks -= n
            if now in marks:
                melody.append('|')
    for i in range(0, len(data), 2):
        op, arg = data[i:i+2]
        if op <= 0x80:
            timed(op, arg)
        elif op == 0x81:
            chord_events.append((now, op, arg))
        elif op == 0x82:
            v = chr(65+arg) if arg < 26 else 'cheer' if arg == 37 else str(arg-26) if arg < 37 else str(arg-38+11)
            melody.append('{say:' + v + '}')
        elif op == 0x83:
            melody.append('{show:' + (chr(arg) if arg >= 65 else '#'+str(arg)) + '}')
        else:
            raise ValueError('bad opcode')
    # Melody reparse must reproduce timed and UI events (with splits coalesced).
    return ' '.join(melody), chord_events


def merge_events(melody, chords):
    """Interleave chord/UI events before the timed event at the same tick.
    The byte format has no tie opcode: changes must fall at note boundaries."""
    timed = {t for t, op, _ in melody if op <= 0x80}
    need(all(t in timed for t, _, _ in chords), 'chord changes must align with a melody boundary')
    ordered = [(t, 0, i, op, arg) for i, (t, op, arg) in enumerate(chords)]
    ordered += [(t, 1, i, op, arg) for i, (t, op, arg) in enumerate(melody)]
    return bytes(v for _, _, _, op, arg in sorted(ordered) for v in (op, arg))


def compile_song(song):
    title = song['title']
    need(isinstance(title, str) and 0 < len(title) <= 23 and all(32 <= ord(c) <= 126 for c in title), 'bad title')
    need(song['meter'] in METERS and type(song['bpm']) is int and 40 <= song['bpm'] <= 200, 'bad meter/tempo')
    need(song.get('key') in ('C', 'F', 'G'), 'child-friendly key required')
    need(isinstance(song['source'], str) and song['source'].strip(), 'source attribution required')
    pickup = 0
    if song.get('pickup', '0') != '0':
        m = re.fullmatch(r'(1|2|4|8|16)(\.?)(t?)', song['pickup'])
        need(m is not None, 'bad pickup duration')
        pickup = duration(*m.groups())
    melody, lengths = parse_melody(song['melody'])
    bar = METERS[song['meter']]
    need(pickup < bar, 'pickup exceeds bar')
    expected = [bar] * len(lengths)
    if pickup:
        expected[0] = pickup
        expected[-1] = bar - pickup
    need(lengths == expected, f'bad bars {lengths}; expected {expected}')
    need(sum(lengths) <= 65535, 'song too long')
    data = merge_events(melody, parse_chords(song['chords'], lengths))
    text, chords = canonical(data, bar, pickup)
    # Canonical duration/bar spelling must be lossless. This is also exercised
    # for every source record by --check, not just by a developer-only test.
    decoded, bars = parse_melody(text)
    need(merge_events(decoded, chords) == data and bars == lengths, 'canonical round trip differs')
    need(type(song.get('cheer', False)) is bool, 'cheer must be boolean')
    return data, (song['bpm'], bar, pickup, int(song.get('cheer', False)) | (2 if song['meter'] == '6/8' else 0))


def generated(source):
    need(source['format'] == 1, 'unknown source format')
    songs = source['songs']
    need(len(songs) == 29, 'expected 27 pads + abc + count')
    need([s.get('pad') for s in songs[:27]] == list(range(27)), 'pad order/uniqueness')
    need([s.get('special') for s in songs[27:]] == ['abc', 'count'], 'special order')
    stream, records = bytearray(), []
    for song in songs:
        try:
            data, meta = compile_song(song)
        except (ValueError, KeyError, AttributeError) as e:
            raise ValueError(f'{song.get("title", "?")}: {e}') from e
        records.append((len(stream), len(data), *meta))
        stream.extend(data)
    total = len(stream) + len(records) * (8 + 24)
    need(total <= CAP, f'song tables {total} exceed {CAP}')
    lines = ['/* SPDX-License-Identifier: GPL-3.0-only',
             ' * Copyright (C) 2026 ChordBoy contributors',
             ' * Generated by tools/gen_songs.py; edit banks/songs.json. */',
             f'#define CB_KID_SONG_DATA_BYTES {len(stream)}u',
             f'#define CB_KID_SONG_TABLE_BYTES {total}u',
             'const cb_kid_song_t cb_kid_songs[CB_KID_SONG_RECORDS] = {']
    lines += ['    {' + ', '.join(map(str, r)) + '},' for r in records]
    lines += ['};', 'const char cb_kid_song_titles[CB_KID_SONG_RECORDS][24] = {']
    lines += ['    ' + json.dumps(s['title']) + ',' for s in songs]
    lines += ['};', 'const uint8_t cb_kid_song_data[] = {']
    for s, r in zip(songs, records):
        lines.append(f'    /* {s["title"]} */')
        data = stream[r[0]:r[0]+r[1]]
        lines += ['    ' + ','.join(f'0x{v:02x}' for v in data[i:i+20]) + ',' for i in range(0, len(data), 20)]
    return '\n'.join(lines + ['};', '']), total, len(stream)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--check', action='store_true')
    ap.add_argument('--output', type=Path, default=OUTPUT, help='optional build/gen copy')
    a = ap.parse_args()
    try:
        text, total, stream = generated(json.loads((ROOT / 'banks/songs.json').read_text()))
    except (ValueError, KeyError) as e:
        ap.error(str(e))
    if a.check:
        if not a.output.exists() or a.output.read_text() != text:
            ap.error('song header is stale; run tools/gen_songs.py')
    else:
        a.output.parent.mkdir(parents=True, exist_ok=True)
        a.output.write_text(text)
    print(f'29 songs: {stream} stream + 232 index + 696 titles = {total}/{CAP} bytes; validation/round-trip OK')


if __name__ == '__main__':
    main()
