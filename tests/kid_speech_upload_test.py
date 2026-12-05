#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ChordBoy contributors
"""Generator/source audit and host uploader against packed fake MIDI replies."""
import hashlib
import json
from pathlib import Path
import struct
import sys
import unittest
from unittest.mock import patch
import zlib

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from fm1_install import pack7, unpack7
from kidboy_backup import frame
from gen_speech import NAMES, pack, validate
from kid_speech_upload import SpeechTransfer


class FakeMidi:
    def __init__(self, bank):
        self.bank=bank
        self.sent=[]
        self.reply=None
        self.fail=None
        self.bad_offset=False

    def send(self, message):
        assert len(message)<=640
        raw=unpack7(message[1:-1]); assert raw[:3]==b'\0\x59\x62'
        size=int.from_bytes(raw[3:6],'little'); body=raw[6:-1]
        assert len(body)==size and (~sum(body)&255)==raw[-1]
        self.sent.append(body)
        op=body[0]
        result=bytes((0,op))
        if op==0:
            count,size,crc=validate(self.bank)
            result+=struct.pack('<BHIII',1,count,11025,size,crc)
        elif op==2:
            result+=struct.pack('<I',int.from_bytes(body[1:5],'little')+int(self.bad_offset))
        elif op==3:
            result+=struct.pack('<H',self.bank[6])
        self.reply=None if op==self.fail else frame(0x63,result,pack7)
        return True

    def read(self, timeout):
        reply,self.reply=self.reply,None
        return reply


class SpeechTests(unittest.TestCase):
    def setUp(self):
        self.bank=(ROOT/'assets/speech/speech.cbsp').read_bytes()
        self.link=FakeMidi(self.bank)
        self.transfer=SpeechTransfer(self.link,pack7,unpack7)

    def test_assets(self):
        m=json.loads((ROOT/'assets/speech/manifest.json').read_text())
        self.assertEqual(len(NAMES),38)
        self.assertEqual(set(m['source_sha256']),{n+'.mp3' for n in NAMES})
        for name,want in m['source_sha256'].items():
            self.assertEqual(hashlib.sha256((ROOT/'assets/speech/source'/name).read_bytes()).hexdigest(),want)
            source=Path.home()/'code/little-racers/public/audio'/name
            if source.exists():
                self.assertEqual(hashlib.sha256(source.read_bytes()).hexdigest(),want)
        self.assertEqual(validate(self.bank),(38,90197,0xc1b23c66))
        self.assertNotEqual(self.bank[0x6000:0x6004],b'FSMP')
        for c in m['clips']:
            data=(ROOT/'assets/speech'/(c['name']+'.ima')).read_bytes()
            self.assertEqual(len(data),(c['samples']+1)//2)
            self.assertEqual(data,self.bank[4096+c['offset']:4096+c['offset']+len(data)])
            self.assertEqual(hashlib.sha256(data).hexdigest(),c['sha256'])

    def test_upload_order_and_pages(self):
        self.transfer.upload(self.bank)
        ops=[b[0] for b in self.link.sent]
        self.assertEqual(ops[0],1)
        self.assertEqual(ops[-2:],[3,0])
        pages=[b for b in self.link.sent if b[0]==2]
        offsets=[int.from_bytes(b[1:5],'little') for b in pages]
        self.assertEqual(offsets,list(range(4096,len(self.bank),256))+[0,256])
        for body in pages:
            off=int.from_bytes(body[1:5],'little')
            self.assertEqual(body[5:],self.bank[off:off+len(body)-5])
        self.assertEqual(sum(len(b)-5 for b in pages),90197+332)

    def test_invalid_before_begin(self):
        for off in (0,5,12,16,25,328,4096,len(self.bank)-1):
            bank=bytearray(self.bank);bank[off]^=1
            with self.assertRaises(ValueError):self.transfer.upload(bank)
            self.assertEqual(self.link.sent,[])
        with self.assertRaises(ValueError): validate(self.bank[:-1])

    def test_no_retry_and_abort(self):
        self.link.fail=3
        with self.assertRaisesRegex(ValueError,'timeout'):self.transfer.upload(self.bank)
        self.assertEqual(sum(b[0]==3 for b in self.link.sent),1)
        self.assertEqual(self.link.sent[-1],b'\4')
        # BEGIN may have succeeded but lost its ACK; leave its bounded lease
        # to expire rather than sending more mutations on an uncertain start.
        self.link=FakeMidi(self.bank);self.link.fail=1
        with self.assertRaises(ValueError):SpeechTransfer(self.link,pack7,unpack7).upload(self.bank)
        self.assertEqual(len(self.link.sent),1)

    def test_bad_ack(self):
        self.link.bad_offset=True
        with self.assertRaisesRegex(ValueError,'offset'):self.transfer.upload(self.bank)
        self.assertEqual([b[0] for b in self.link.sent],[1,2,4])

    def test_fsmp_guard(self):
        # Force the legacy magic across a clip boundary at the forbidden slot.
        first=b'\0'*0x5000+b'FS'
        second=b'MP'+b'\0'*12
        with patch('gen_speech.sampleio.ima_encode',side_effect=[(first,(0,0)),(second,(0,0))]):
            bank=pack([('a',[0]*(len(first)*2)),('b',[0]*(len(second)*2))])
        self.assertNotEqual(bank[0x6000:0x6004],b'FSMP')
        self.assertEqual(struct.unpack_from('<I',bank,32)[0],len(first)+1)
        validate(bank)

    def test_small_and_max_header(self):
        for count in (1,38,64):
            bank=pack([(str(i),[0,1,-1,2,-2]) for i in range(count)])
            self.assertEqual(validate(bank)[0],count)
            link=FakeMidi(bank)
            SpeechTransfer(link,pack7,unpack7).upload(bank)
            pages=[b for b in link.sent if b[0]==2 and int.from_bytes(b[1:5],'little')<4096]
            self.assertEqual(sum(len(p)-5 for p in pages),28+8*count)


if __name__=='__main__':unittest.main()
