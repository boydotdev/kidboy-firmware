# Kidboy persistence and the flash map

Kidboy keeps one small record of its own, the **KBS1 session**: the current
card, sound and song speed, so the toy wakes up where it was left. Volume is
the MASTER pot, read live; it needs no record. Everything goes through Felucca's
unchanged commit-last, verified A/B store (`storage.c`, 4 KiB sector pairs,
payload from +256, sequence numbers and CRC per copy), so a power cut leaves the
older valid copy or the defaults, never a torn record.

## KBS1 v1 (16 bytes, little-endian)

| Offset | Field |
| ---: | --- |
| 0 | `"KBS1"` |
| 4 | version = 1 |
| 5 | flags = 0 (others invalid) |
| 6 | LE16 size = 16 |
| 8 | card 0..3 (SONGS, LETTERS, NUMBERS, PIANO) |
| 9 | sound 0..16 (KID-MODE.md §5 table; 10..16 appended in task 2540) |
| 10 | speed 50..150, multiple of 10 (percent) |
| 11 | reserved = 0 |
| 12 | LE32 CRC-32 (IEEE) of bytes 0..11 |

`kid_store.c` encodes/decodes it; a wrong magic, version, flag, size, reserved
byte, field range or CRC is rejected and the toy boots the defaults (SONGS,
sound 0 PIANO, 100 %). Felucca stores it as `OBJ_AUTOSAVE` at **0xE5000 / 0xE6000**.

**When it is written.** A card, sound or speed change marks the session dirty.
The main loop (`cb_app_service`) writes it once the toy has been quiet: nothing
held, no song, no queued input, no audio for 1 s, at least 1.5 s after the last
change and 2 s after the previous write (`cb_save_due`). The store adapter
re-checks quiet under the IRQ lock and pauses the audio control block only for
the flash transaction (`cb_flash_busy`). A refused write stays pending. Nothing
else is ever saved: playing never writes flash.

## Flash map: what Kidboy touches and what it keeps clear

| Range | Owner / content | Kidboy |
| --- | --- | --- |
| 0x00000–0x92FFF | firmware image (OTA writes only here) | replaced by an install |
| 0x97000–0x98FFF | ChordBoy `CBKB` active key bank (Felucca project 0) | never read, written or erased |
| 0x99000–0x9AFFF | ChordBoy `CBS1` session (project 1) | never read, written or erased |
| 0x9B000–0x9CFFF | ChordBoy `CBO1` bank origin (project 2) | never read, written or erased |
| 0x9D000–0x9EFFF | ChordBoy `CBSQ` sequences (project 3) | never read, written or erased |
| 0x9F000, 0xFE000 | Felucca FM6 user-patch pair | never touched |
| 0xA0000–0xBFFFF | ChordBoy `CBUS` user bank slots 01–16 | never read, written or erased |
| 0xC0000–0xC1FFF | ChordBoy `CBRT` MIDI routing matrix | never read, written or erased |
| 0xC2000–0xDBFFF | `CBSP` kid voice store (KID-SPEECH.md) | read in place; written only by the speech uploader |
| 0xDC000–0xDFFFF | ChordBoy user patch banks (Felucca `OBJ_UPRESET0/1`) | never read, written or erased |
| 0xE0000–0xE4FFF | Felucca OTA loader staging | used by updates only |
| **0xE5000–0xE6FFF** | **Kidboy `KBS1` session** (Felucca autosave pair, unused by ChordBoy) | read at boot; written when quiet |
| 0xE7000 | Felucca FM6 voice bank | never touched |
| 0xFC000–0xFDFFF | `CBC` v1 panel calibration (Felucca settings) | shared with ChordBoy, same 32-byte format |

`storage_adapter.c` admits exactly one object id (`CB_STORE_KID`) and maps it to
`OBJ_AUTOSAVE`; every other id returns −1 before touching flash, and
`tests/kid_app_test.c` asserts the app never even asks for another. Felucca's
storage object count is its upstream default, so no ChordBoy slot mapping is
compiled in. Consequence: **flashing back to ChordBoy finds its keys, banks,
sequences, routing and user sounds exactly as it left them**, and flashing
Kidboy again finds its own session. Calibration is the one shared record, so a
calibration done under either firmware holds for both. Reinstalling stock V15
may overwrite the Felucca areas; then Kidboy boots its defaults.

## Backup protocol (SysEx 0x60 / reply 0x61)

Felucca's bounded, checksummed frame (`F0 pack7(00 59 cmd len24 body chk) F7`).
The only object is **id 64** (`CB_STORE_KID`, 16 bytes); ChordBoy's ids 0–31 are
refused (`CB_INVALID`) for reading and writing, so neither product's tool can
corrupt the other. Reply body: `status, object_id, total_len_LE16, offset_LE16`,
then at most 24 bytes.

| Op | Request | Rule |
| --- | --- | --- |
| 0 GET | op, id, offset_LE16 | offset 0 captures the live session |
| 1 BEGIN | op, id, size_LE16 (=16), CRC32_LE32 | starts a 10 s lease |
| 2 DATA | op, id, offset_LE16, 1..24 bytes | contiguous |
| 3 COMMIT | op, id | CRC and KBS1 decode; `CB_BUSY` unless quiet (nothing held, no song); writes, then the control context applies it (stops everything, loads the sound, shows the card) |
| 4 END | op, any id | releases the lease |

Host tool: `tools/kidboy_backup.py` (format `kidboy-backup` v1, JSON with
base64 + CRC per object), used by `tools/fm1_install.py --backup FILE` /
`--restore FILE`. The speech uploader (cmd 0x62) shares the transfer scratch and
excludes backup while its lease is held (KID-SPEECH.md).
