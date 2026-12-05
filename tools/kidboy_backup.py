# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ChordBoy contributors
"""Kidboy session record and object transfer; no MIDI backend is opened here.

The firmware exposes exactly one object over SysEx 0x60/0x61: the 16-byte KBS1
session (id 64). It never serves or accepts ChordBoy's objects (ids 0..31)."""
import base64
import binascii
import json
import struct
import time
import zlib

KID_OBJECT, KID_SIZE = 64, 16
OBJECT_SIZES = {KID_OBJECT: KID_SIZE}
FORMAT = 'kidboy-backup'
CARDS, SOUNDS = 4, 17  # firmware kid_screen.h CB_KID_SOUNDS


def encode_session(card=0, sound=0, speed=100):
    if not (0 <= card < CARDS and 0 <= sound < SOUNDS and 50 <= speed <= 150 and speed % 10 == 0):
        raise ValueError('invalid session')
    body = b'KBS1\x01\0' + struct.pack('<H', KID_SIZE) + bytes((card, sound, speed, 0))
    return body + struct.pack('<I', zlib.crc32(body))


def validate_record(object_id, data):
    if object_id not in OBJECT_SIZES or len(data) != OBJECT_SIZES[object_id]:
        raise ValueError('unknown object or wrong size')
    if data[:4] != b'KBS1' or data[4] != 1 or data[5] or data[11] or struct.unpack_from('<H', data, 6)[0] != len(data):
        raise ValueError('record schema or length mismatch')
    if zlib.crc32(data[:-4]) != struct.unpack_from('<I', data, len(data)-4)[0]:
        raise ValueError('record CRC mismatch')
    encode_session(*data[8:11])  # semantic validation as on firmware restore
    return data


def object_json(object_id, data):
    return {'id': object_id, 'size': len(data), 'crc': zlib.crc32(data),
            'data': base64.b64encode(data).decode('ascii')}


def parse_backup(document):
    if document.get('format') != FORMAT or document.get('version') != 1:
        raise ValueError('not a Kidboy backup v1 (ChordBoy backups belong to chordboy-firmware)')
    result = {}
    for obj in document.get('objects', []):
        object_id = obj['id']
        if object_id in result:
            raise ValueError('duplicate backup object')
        try:
            data = base64.b64decode(obj['data'], validate=True)
        except (ValueError, binascii.Error) as exc:
            raise ValueError('invalid base64') from exc
        if len(data) != obj['size'] or zlib.crc32(data) != obj['crc']:
            raise ValueError('backup size/CRC mismatch')
        if object_id not in OBJECT_SIZES:
            raise ValueError('unsupported backup object')
        result[object_id] = validate_record(object_id, data)
    if not result:
        raise ValueError('empty backup')
    return result


def frame(command, body, pack7):
    raw = bytes((0, 0x59, command)) + len(body).to_bytes(3, 'little') + body + bytes((~sum(body) & 255,))
    return b'\xf0' + pack7(raw) + b'\xf7'


class Transfer:
    def __init__(self, link, pack7, unpack7):
        self.link, self.pack7, self.unpack7 = link, pack7, unpack7

    def request(self, body):
        # Mutations are never retried automatically: a lost COMMIT ACK may mean success.
        if not self.link.send(frame(0x60, body, self.pack7)):
            raise ValueError('USB transfer send failed')
        end = time.monotonic()+3
        while time.monotonic() < end:
            pkt = self.link.read(end-time.monotonic())
            if pkt is None:
                break
            if pkt[:1] != b'\xf0' or pkt[-1:] != b'\xf7':
                continue
            raw = self.unpack7(pkt[1:-1])
            if len(raw) < 13 or raw[:3] != b'\0\x59\x61':
                continue
            n = int.from_bytes(raw[3:6], 'little')
            if len(raw) != n+7 or (~sum(raw[6:-1]) & 255) != raw[-1] or raw[7] != body[1]:
                raise ValueError('invalid USB backup reply')
            if raw[6]:
                raise ValueError(f'device refused backup operation (status {raw[6]}; release keys and wait quietly)')
            return raw[6:-1]
        raise ValueError('USB backup timeout; firmware may not be Kidboy')

    def read(self, object_id):
        out = bytearray()
        total = None
        while total is None or len(out) < total:
            reply = self.request(bytes((0, object_id)) + struct.pack('<H', len(out)))
            size, offset = struct.unpack_from('<HH', reply, 2)
            if size not in (0, OBJECT_SIZES[object_id]) or offset != len(out) or (total is not None and size != total):
                raise ValueError('inconsistent object transfer')
            total = size
            if len(reply) != 6 + min(24, total-offset):
                raise ValueError('truncated object transfer')
            out.extend(reply[6:])
        return validate_record(object_id, bytes(out)) if out else b''

    def write(self, object_id, data):
        validate_record(object_id, data)
        self.request(bytes((1, object_id)) + struct.pack('<HI', len(data), zlib.crc32(data)))
        for offset in range(0, len(data), 24):
            self.request(bytes((2, object_id)) + struct.pack('<H', offset) + data[offset:offset+24])
        self.request(bytes((3, object_id)))

    def close(self):
        self.request(bytes((4, 0)))


def backup_device(dev, pack7, unpack7):
    transfer = Transfer(dev.link, pack7, unpack7)
    try:
        objects = [object_json(i, transfer.read(i)) for i in OBJECT_SIZES]
        return {'format': FORMAT, 'version': 1, 'firmware': dev.id.text, 'objects': objects}
    finally:
        transfer.close()


def restore_device(dev, document, pack7, unpack7):
    objects = parse_backup(document)  # validate the entire file before any device mutation
    transfer = Transfer(dev.link, pack7, unpack7)
    try:
        for object_id, data in sorted(objects.items()):
            transfer.write(object_id, data)
    finally:
        transfer.close()
