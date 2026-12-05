#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ChordBoy contributors
"""Upload a validated CBSP voice bank to Kidboy (nothing held, no song playing).

No MIDI imports/discovery unless main() is invoked. No firmware install, reset,
or automatic mutation retry. --check validates the file without opening MIDI.
"""
import argparse
from pathlib import Path
import struct
import time

from kidboy_backup import frame
from gen_speech import validate, DATA_OFF


class SpeechTransfer:
    def __init__(self, link, pack7, unpack7):
        self.link, self.pack7, self.unpack7 = link, pack7, unpack7

    def request(self, body):
        if not self.link.send(frame(0x62, body, self.pack7)):
            raise ValueError('speech send failed')
        end = time.monotonic()+3
        while time.monotonic() < end:
            pkt = self.link.read(end-time.monotonic())
            if pkt is None:
                break
            if pkt[:1] != b'\xf0' or pkt[-1:] != b'\xf7':
                continue
            raw = self.unpack7(pkt[1:-1])
            if raw[:3] != b'\0\x59\x63':
                continue
            if len(raw) < 9:
                raise ValueError('truncated speech reply')
            n = int.from_bytes(raw[3:6], 'little')
            reply = raw[6:-1]
            if len(raw) != n+7 or n < 2 or (~sum(reply) & 255) != raw[-1] or reply[1] != body[0]:
                raise ValueError('invalid speech reply')
            if reply[0]:
                raise ValueError(f'speech operation refused (status {reply[0]}; release keys and stop the song)')
            expected = {0: 17, 1: 2, 2: 6, 3: 4, 4: 2}[body[0]]
            if len(reply) != expected:
                raise ValueError('wrong speech reply size')
            return reply
        raise ValueError('speech timeout; operation was not retried')

    def info(self):
        reply = self.request(b'\0')
        state = reply[2]
        count, rate, size, crc = struct.unpack_from('<HIII', reply, 3)
        if state > 2:
            raise ValueError('invalid speech state')
        return state, count, rate, size, crc

    def upload(self, bank):
        count, size, crc = validate(bank)  # Entire bank checked before BEGIN.
        begun = False
        try:
            self.request(b'\1'+struct.pack('<II', size, crc))
            begun = True
            hsize = 28+8*count
            for start, stop in ((DATA_OFF, len(bank)), (0, hsize)):
                for offset in range(start, stop, 256):
                    reply = self.request(b'\2'+struct.pack('<I', offset)+bank[offset:min(offset+256, stop)])
                    if struct.unpack_from('<I', reply, 2)[0] != offset:
                        raise ValueError('speech WRITE offset mismatch')
            reply = self.request(b'\3')
            if struct.unpack_from('<H', reply, 2)[0] != count:
                raise ValueError('speech COMMIT count mismatch')
            begun = False
            if self.info() != (1, count, 11025, size, crc):
                raise ValueError('speech verification INFO mismatch')
        finally:
            if begun:
                # ABORT only ends the lease. It never erases a committed bank.
                try:
                    self.request(b'\4')
                except ValueError:
                    pass


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('bank', type=Path, nargs='?', default=Path(__file__).resolve().parents[1]/'assets/speech/speech.cbsp')
    ap.add_argument('--port')
    ap.add_argument('--check', action='store_true')
    ap.add_argument('--info', action='store_true')
    a = ap.parse_args()
    bank = a.bank.read_bytes()
    count, size, crc = validate(bank)
    if a.check:
        print(f'CBSP valid: {count} clips, {size} data bytes, CRC {crc:08x}; no MIDI opened')
        return
    from fm1_install import MidoBackend, Updater, pack7, unpack7
    up = Updater(MidoBackend(), a.port)
    dev = up.find()
    if dev is None or dev.id.loader or dev.id.text != 'FM-1_938':
        if dev is not None:
            dev.link.close()
        raise SystemExit('Kidboy FM-1_938 application not found')
    try:
        transfer = SpeechTransfer(dev.link, pack7, unpack7)
        if not a.info:
            transfer.upload(bank)
        print('state, clips, rate, data bytes, CRC:', transfer.info())
    finally:
        dev.link.close()


if __name__ == '__main__':
    main()
