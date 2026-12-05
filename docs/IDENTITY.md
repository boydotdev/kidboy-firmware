# Kidboy identity

Kidboy keeps **FM-1_938**, the identity reserved for the rebuilt Felucca-based
FM-1 family (first used by ChordBoy 0.5), so Felucca's loader handshake and
`tools/fm1_install.py` accept the package and switching between Kidboy and
ChordBoy is an ordinary own-loader update. The *brand* differs, so a person or
tool can tell them apart. `firmware/chordboy/identity.h` is the source of truth
(its `CHORDBOY_*` macro names are inherited; `tools/build.py` reads them):

| Field | Kidboy | (ChordBoy, for contrast) |
| --- | --- | --- |
| Package marker and running SysEx handshake | `FM-1_938` | `FM-1_938` |
| Version shown on the boot splash | `KIDBOY 0.1` | `ChordBoy 0.5` |
| USB manufacturer | `Kidboy` | `ChordBoy` |
| USB product (MIDI port name) | `KIDBOY FM-1` | `ChordBoy FM-1` |
| Package file | `kidboy.fwsc` | `chordboy.fwsc` |

Because both report `FM-1_938`, the installer's return check cannot tell the two
apart: after an install, confirm the splash text and port name (INSTALL.md).
The backup protocols cannot be confused either: Kidboy serves only object 64,
ChordBoy only objects 0–31. Keep Felucca's loader `ota-FM-1_015`,
`FELUCCA-LOADER-1` marker and descriptor layout unchanged. USB VID stays
`0x1209`, app PID `0x0001`, loader PID `0x0002` (usb.c/loader.c). The product
name contains `FM-1`, matching the installer's port discovery regex
(`tests/chordboy_identity_test.py` checks it, the UTF-16 descriptors and the
package marker).

The collision audit below was made for 938 when ChordBoy reserved it; it holds
for Kidboy unchanged.

## Collision audit (2026-10-14)

Felucca `tools/build.py` encodes releases as `FM-1_9XY`: X/Y are the one-digit
major/minor; patch, fourth component and suffix do not change identity. Default
nonrelease is 900. Local upstream tags show Felucca 1.x families 1.0, 1.1, 1.4,
1.5 and 1.6: 910, 911, 914, 915, 916. In particular 1.6.1 is 916.
The 1.x scheme can occupy 910..919; it cannot be 938.

Known identity to recognise/refuse for ChordBoy backup/restore: **ChoralRoot
FM-1_920**. It is not this product or a supported source format. Other known
identities are legacy ChordBoy 937, earlier custom firmware 996 and official
V15 015. These came from the allowed requirements; no legacy source was read.

[Sloop's build](https://github.com/isod89/sloop-fm1/blob/d315ad88c5fbaad232ce9426b06db66395bd87db/tools/build.py)
at d315ad88 uses the same major/minor formula; its published tags through 2.6
occupy 920..926 (2.4.1 belongs to 924). Dev builds use 900.
[Melodee's build](https://github.com/keremimo/melodee/blob/16daf99ea797f2e4f6b5e40065942df3648d08b9/tools/build.py)
at 16daf99e allows a two-digit minor, and when a patch is specified uses a
zero-padded two-digit minor plus patch: 1.2.1 → 91021; 0.11.1 → 90111.
Its tags through 1.4.0-rc.4 have no major-3/minor-8 release; 938 is unoccupied.
The GitHub tag inventories and an exact identity web search found no known 938
firmware. This is an evidence-based choice, not a central registration: recheck
before release, and do not invent future arithmetic version identities.

Felucca's CLI checks the model prefix (`FM-1` vs `ota-FM-1`) and loader marker,
not a hard-coded app version allowlist.
