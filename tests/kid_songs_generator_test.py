#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ChordBoy contributors
"""Source compiler, byte format, canonical round trips and rejection boundaries."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import gen_songs as g


class Songs(unittest.TestCase):
    def setUp(self):
        self.source = json.loads((ROOT/'banks/songs.json').read_text())

    def reject(self, edit, message):
        edit(self.source)
        with self.assertRaisesRegex(ValueError, message):
            g.generated(self.source)

    def test_all_records_and_cap(self):
        header, size, stream = g.generated(self.source)
        self.assertEqual(size, stream + 29*32)
        self.assertLessEqual(size, 6144)
        self.assertEqual(header, g.OUTPUT.read_text())
        for song in self.source['songs']:
            data, _ = g.compile_song(song)
            melody, bars = g.parse_melody(song['melody'])
            self.assertEqual(sum(bars), sum(data[i+1] for i in range(0, len(data), 2) if data[i] <= 0x80))
            self.assertTrue(all(55 <= op <= 84 or 0x80 <= op <= 0x83 for op in data[::2]))

    def test_format_known_bytes(self):
        data, meta = g.compile_song(self.source['songs'][0])
        self.assertEqual(data[:10], bytes.fromhex('81 00 3c 0c 3c 0c 43 0c 43 0c'))
        self.assertEqual(meta, (100, 48, 0, 0))
        self.assertEqual(g.duration('8', '', 't'), 4)
        self.assertEqual(g.duration('8', '.', ''), 9)
        self.assertEqual(g.duration('16', '.', 't'), 3)
        ev, _ = g.parse_melody('B#3 Cb4 r/8 {say:A} {say:10} {say:cheer} {show:Z} {show:#25}')
        self.assertEqual(ev[:2], [(0, 60, 12), (12, 59, 12)])
        self.assertEqual(ev[-5:], [(30, 0x82, 0), (30, 0x82, 36), (30, 0x82, 37), (30, 0x83, 90), (30, 0x83, 25)])
        self.assertEqual(g.parse_chords('C Dbm D7 Ebmaj7 Fm7 -', [36]),
                         [(0, 129, 0), (6, 129, 0x11), (12, 129, 0x22), (18, 129, 0x43), (24, 129, 0x35), (30, 129, 255)])

    def test_abc_letters_follow_the_sung_syllables(self):
        """Task 2540: each letter appears on the note that sings it (Twinkle
        tune: L-M-N-O are four eighths, W spans dou-ble-u, Y and Z land on
        'Y and Z'), so the glyph never runs ahead of the voice."""
        events, _ = g.parse_melody(self.source['songs'][27]['melody'])
        notes = [(t, op) for t, op, _ in events if op < 0x80]
        shown = {chr(arg): t for t, op, arg in events if op == 0x83}
        sung = 'ABCD EFG HIJK LMNOP QRS TUV WWWX Y_Z'.replace(' ', '')
        expect = {}
        for (t, _), letter in zip(notes, sung):
            expect.setdefault(letter, t)
        expect.pop('_')
        self.assertEqual(sorted(shown), [chr(65+i) for i in range(26)])
        self.assertEqual(shown, expect)
        # Second half ("Now I know my ABCs ...") shows nothing new.
        self.assertEqual(max(shown.values()), expect['Z'])

    def test_invalid_roster(self):
        self.reject(lambda d: d['songs'][1].update(pad=0), 'pad order')
        self.setUp()
        self.reject(lambda d: d['songs'].pop(), 'expected 27')
        self.setUp()
        self.reject(lambda d: d['songs'][27].update(special='count'), 'special order')

    def test_invalid_melody(self):
        for token in ('F3', 'C#6', 'C4/3', 'C4/16.', 'C4/0', 'Q4', 'r/999', '{say:11}', '{show:#26}'):
            with self.subTest(token=token), self.assertRaises(ValueError):
                g.parse_melody(token)
        self.reject(lambda d: d['songs'][0].update(melody='C4 | C4'), 'bad bars')

    def test_invalid_metadata(self):
        for field, value in [('title', 'X'*24), ('title', 'BAD\nTITLE'), ('bpm', 0), ('meter', '5/4'), ('key', 'B'), ('source', ''), ('pickup', '9')]:
            with self.subTest(field=field, value=value), self.assertRaises(ValueError):
                g.compile_song(dict(self.source['songs'][0], **{field:value}))

    def test_invalid_chords(self):
        for text, lengths in [('C', [48, 48]), ('Cdim', [48]), ('C/2 G', [48]), ('C/4 G/4', [48]), ('C D E F G', [48])]:
            with self.subTest(text=text), self.assertRaises(ValueError):
                g.parse_chords(text, lengths)
        self.reject(lambda d: d['songs'][0].update(chords='C/8 G/2. C/8 | '+' | '.join(d['songs'][0]['chords'].split('|')[1:])), 'align')

    def test_cap_is_real(self):
        self.reject(lambda d: d['songs'][0].update(melody=' | '.join([d['songs'][0]['melody']]*24), chords=' | '.join([d['songs'][0]['chords']]*24)), 'exceed 6144')

    def test_check_rejects_drift(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)/'kid_songs_data.h'
            cmd = [sys.executable, str(ROOT/'tools/gen_songs.py'), '--output', str(path)]
            subprocess.run(cmd, check=True, capture_output=True)
            subprocess.run(cmd+['--check'], check=True, capture_output=True)
            path.write_text(path.read_text()+'/* stale */\n')
            r = subprocess.run(cmd+['--check'], capture_output=True, text=True)
            self.assertNotEqual(r.returncode, 0)
            self.assertIn('stale', r.stderr)


if __name__ == '__main__':
    unittest.main()
