# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ChordBoy contributors
"""Discovery uses a fake backend only: never imports mido or probes hardware."""
import re
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import fm1_install as installer

class Backend:
    def input_names(self):
        return ['KIDBOY FM-1', 'Felucca', 'FM-1', 'other synth']

assert installer.Updater(Backend()).candidates(True) == ['KIDBOY FM-1', 'Felucca', 'FM-1']
assert installer.PORT_RE.search('KIDBOY FM-1')
root = Path(__file__).resolve().parents[1]
identity = (root / 'firmware/chordboy/identity.h').read_text()
fields = dict(re.findall(r'^#define CHORDBOY_(\w+) "([^"]+)"', identity, re.M))
assert fields == {'ID': 'FM-1_938', 'VERSION': 'KIDBOY 0.1', 'USB_MAKER': 'Kidboy',
                  'USB_PRODUCT': 'KIDBOY FM-1', 'PACKAGE': 'kidboy.fwsc'}, fields
for key in ('USB_MAKER', 'USB_PRODUCT'):  # the USB string descriptors spell the same text
    raw = re.search(r'^#define CHORDBOY_%s_UTF16 \{(.*)\}' % key, identity, re.M)[1]
    items = [int(x) if x.strip().isdigit() else ord(x.strip()[1]) for x in raw.split(',')]
    text = ''.join(chr(c) for c in items[2::2])
    assert items[0] == len(items) and items[1] == 3 and text == fields[key] and not any(items[3::2]), key
pkg = root / 'build/kidboy.fwsc'
if pkg.exists():
    assert installer.product_of(pkg.read_bytes()) == 'FM-1_938'
# No button gesture reaches UBOOT: boot.c enters rescue only on the USB soft key.
boot = (root / 'firmware/chordboy/boot.c').read_text()
calls = [m.start() for m in re.finditer(r'cb_enter_rescue\(\);', boot)]
assert len(calls) == 1 and boot[calls[0] - 40:calls[0]].strip().endswith('if (usb.uboot_req)'), 'UBOOT gesture'
assert 'HOLD: UBOOT' not in boot and 'together' not in boot
print('Kidboy package/installer identity, USB strings, no UBOOT button gesture, cached-name discovery PASS')

class Link:
    def __init__(self):
        self.packet = None
    def drain(self):
        self.packet = None
    def send(self, data):
        assert data == installer.HS_QUERY
        body = bytearray([0, 0x59, 0x11, 28, 0, 0])
        body += b'FM-1_938'.ljust(27, b'\0')
        body.append(~sum(body[6:]) & 255)
        self.packet = b'\xF0' + installer.pack7(body) + b'\xF7'
        return True
    def read(self, timeout):
        packet, self.packet = self.packet, None
        return packet
    def close(self):
        pass

class NamedBackend:
    def __init__(self, name):
        self.name = name
    def input_names(self):
        return [self.name]
    def output_names(self):
        return [self.name]
    def open(self, input_name, output_name):
        assert input_name == output_name == self.name
        return Link()

for name in ('KIDBOY FM-1', 'Felucca', 'FM-1'):
    device = installer.Updater(NamedBackend(name)).find()
    assert device and device.id.text == 'FM-1_938' and not device.id.loader
    assert installer.model_of(device.id.text) == 'FM-1'
print('Kidboy fake-backend handshake under branded and cached port names PASS')
