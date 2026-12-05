# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ChordBoy contributors
"""Kidboy backup tool against a fake device that speaks the firmware's 0x60 protocol.
No MIDI backend is imported; nothing touches hardware."""
import json
import struct
import sys
import zlib
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import kidboy_backup as kb
from fm1_install import pack7, unpack7


class FakeKidboy:
    """Models firmware/chordboy/backup.c: object 64 only, 24-byte chunks, CRC, decode."""
    def __init__(self, record):
        self.record, self.reply, self.staged, self.size, self.crc = record, None, b'', 0, 0

    def answer(self, status, obj, extra=b''):
        body = bytes((status, obj)) + (extra or bytes(4))  # firmware replies are >= 6 bytes
        raw = bytes((0, 0x59, 0x61)) + len(body).to_bytes(3, 'little') + body + bytes((~sum(body) & 255,))
        self.reply = b'\xf0' + pack7(raw) + b'\xf7'

    def send(self, pkt):
        raw = unpack7(pkt[1:-1])
        assert raw[:3] == b'\0\x59\x60'
        n = int.from_bytes(raw[3:6], 'little')
        p = raw[6:6 + n]
        assert (~sum(p) & 255) == raw[6 + n]
        op, obj = p[0], p[1]
        if op == 4:
            return self.answer(0, obj) or True
        if obj != kb.KID_OBJECT:
            return self.answer(1, obj) or True
        if op == 0:
            off = struct.unpack_from('<H', p, 2)[0]
            chunk = self.record[off:off + 24]
            self.answer(0, obj, struct.pack('<HH', len(self.record), off) + chunk)
        elif op == 1:
            self.size, self.crc = struct.unpack_from('<HI', p, 2)
            self.staged = b''
            self.answer(0 if self.size == kb.KID_SIZE else 1, obj)
        elif op == 2:
            self.staged += p[4:]
            self.answer(0, obj)
        elif op == 3:
            ok = len(self.staged) == self.size and zlib.crc32(self.staged) == self.crc
            try:
                kb.validate_record(obj, self.staged)
            except ValueError:
                ok = False
            if ok:
                self.record = self.staged
            self.answer(0 if ok else 1, obj)
        return True

    def read(self, timeout):
        pkt, self.reply = self.reply, None
        return pkt


class Device:
    def __init__(self, link):
        self.link = link
        self.id = type('Id', (), {'text': 'FM-1_938'})()


record = kb.encode_session(2, 7, 80)
assert record[:12] == b'KBS1\x01\x00\x10\x00\x02\x07\x50\x00' and len(record) == 16
assert struct.unpack_from('<I', record, 12)[0] == zlib.crc32(record[:12])
for bad in ((4, 0, 100), (0, 17, 100), (0, 0, 40), (0, 0, 155)):
    try:
        kb.encode_session(*bad)
        raise AssertionError(bad)
    except ValueError:
        pass
for i in range(16):
    corrupt = bytearray(record)
    corrupt[i] ^= 1
    try:
        kb.validate_record(kb.KID_OBJECT, bytes(corrupt))
        raise AssertionError(i)
    except ValueError:
        pass
print('Kidboy backup records: KBS1 layout, ranges, every-byte corruption PASS')

dev = Device(FakeKidboy(record))
document = kb.backup_device(dev, pack7, unpack7)
assert document['format'] == 'kidboy-backup' and document['firmware'] == 'FM-1_938'
assert [o['id'] for o in document['objects']] == [64]
round_trip = json.loads(json.dumps(document))
assert kb.parse_backup(round_trip) == {64: record}
dev.link.record = kb.encode_session(0, 0, 100)
kb.restore_device(dev, round_trip, pack7, unpack7)
assert dev.link.record == record
transfer = kb.Transfer(dev.link, pack7, unpack7)
for chordboy_object in (0, 1, 5, 6, 16):
    try:
        transfer.request(bytes((0, chordboy_object)) + b'\0\0')
        raise AssertionError(chordboy_object)
    except ValueError as exc:
        assert 'refused' in str(exc)
for wrong in ({'format': 'chordboy-backup', 'version': 1, 'objects': []},
              {'format': 'kidboy-backup', 'version': 1, 'objects': []},
              {'format': 'kidboy-backup', 'version': 1,
               'objects': [kb.object_json(0, b'CBKB' + bytes(143))]}):
    try:
        kb.parse_backup(wrong)
        raise AssertionError(wrong)
    except ValueError:
        pass
print('Kidboy backup transfer: fake-device backup/restore, ChordBoy objects refused, ChordBoy files rejected PASS')
