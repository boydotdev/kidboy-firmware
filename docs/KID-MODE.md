# Kidboy — the firmware's spec (Kid Mode)

Kidboy turns the FM-1 into a Yoto-like toddler toy: a few big, obvious things
to do, every press makes a sound, nothing can break. **Kid Mode is the whole
firmware**, a separate build and codebase from ChordBoy (Will, task 2496): there
is no adult app, Options page, toggle or exit gesture. This document is the
contract the code and tests follow; change it in the same commit as behaviour.

History: the design (task 2498) first imagined Kid Mode as a runtime mode of
ChordBoy. Tasks 2499–2502 built the modules (songs, drums, speech, screens) in
the shared codebase; 2503's Options-toggle integration was rejected and
canceled; task 2507 made Kid Mode the only application of this repository and
removed the ChordBoy performance app. Sections below are rewritten for
"always Kid"; where a module task measured something, its doc keeps the detail.

| Module | Doc | Code |
| --- | --- | --- |
| songs: data, generator, pure player | [KID-SONGS.md](KID-SONGS.md) | `kid_songs.{c,h}`, `kid_songs_data.h`, `banks/songs.json` |
| drums on Felucca part 1 | [KID-DRUMS.md](KID-DRUMS.md) | `kid_drums.{c,h}` |
| speech store, decoder, uploader | [KID-SPEECH.md](KID-SPEECH.md) | `speech.{c,h}`, `speech_upload.c` |
| screens, XL face, card icons | [KID-SCREENS.md](KID-SCREENS.md) | `render.c`, `render_kid.c`, `kid_screen.h` |
| the app: state machine, input, persistence, boot | this file, [PERSISTENCE.md](PERSISTENCE.md) | `app.c`, `kid.h`, `kid_store.{c,h}`, `boot.c` |

![Kid Mode screen mockups](kid-mode-mockup.png)

*Design mockup drawn with PIL + Inter Tight + the real Todo Boy sprite before the
firmware renderer existed; the real screens are in `design/kid/` (§7).*

**As shipped in the Kidboy 0.1 release candidate (task 2508):** this document
is the implemented contract, not a future integration plan. The speech bank
is external and must be uploaded separately. Simulator release acceptance
passed; physical installation, speaker balance and device acceptance remain
for the authorized install task. Package/source pins and the exact checklist
are in [releases/kidboy-0.1.md](releases/kidboy-0.1.md).

## 1. Budgets

Measured by `tools/remote_build.sh` on the Lenovo (Docker `fm1-build`); the
current numbers, method and history are in [BUDGETS.md](BUDGETS.md).

| Build | App image (slot 581,564) | RAM .data+.bss (73,728) | Pool (368,640) |
| --- | ---: | ---: | ---: |
| Kidboy 0.1 RC (task 2508) | 350,008 (231,556 spare) | 43,108 (30,620 spare) | 301,984 (66,656 spare) |
| ChordBoy main `ce2e5f5`, for comparison | 359,888 | 61,444 | 311,224 |

The app image is dominated by the Felucca platform Kidboy keeps: the DSP
engines and their factory presets, the CC0 SAMPLE data (126,244 B ADPCM, which
PIANO, FLUTE and SAX need) and the UI faces (S/M/L, plus face X 19,814 B for the
giant glyphs). Removing the ChordBoy application (chord core, motion, sequencer,
banks and factory banks, FX/patch pages, user patches, Options, routing, adult
views, Color Splash) more than paid for every Kid module.

Design-time component budget (task 2498), all met:

| Component | Lives in | Bytes |
| --- | --- | ---: |
| Speech: 38 clips, 11,025 Hz mono IMA ADPCM + table | **flash 0xC2000–0xDBFFF** (not the app) | 90,501 allowance; `speech.cbsp` is 94,293 with its 4 KiB header sector |
| XL glyph face (InterTight 700, 120 px, 1 phase, `0-9 A-Z`) | app | 19,814 measured (allowance 20,035) |
| Song data (29 records + titles + index) | app | 4,340 since task 2540 (cap 6,144, `gen_songs.py`) |
| Card icons (4 × 40×40 4-bit) + palettes | app | 3,328 |
| Speech code (decoder, mixer, store, uploader) | app | 3,244 measured by task 2501 |
| Static RAM: app state 152 B + snapshot 60 B (host sizes) | RAM | well under the 1,024 B allowance |
| Pool | pool | 0: part 1 uses its existing `eng_mem[NPART]` region |

CPU: drums share Felucca's one 8-voice budget, so the worst case stays an 8-voice
render plus part 1's per-part overhead and the speech decode (one ADPCM nibble per
four output samples). Host instructions per sample for PIANO melody + 3 harmony
+ 4 drums measure about 56 % of the worst single-part case
(`tools/kid_drums_tests.sh`). If the image ever gets tight, the first thing to
give up is the XL face size (100 px = 15,096 B, cap height 73 px), not speech.

## 2. Speech

### Clips

From `~/code/little-racers/public/audio/` (ElevenLabs four-voice chorus, free
plan, non-commercial family use, **credit retained**; see PROVENANCE.md):
`A`–`Z` (26), `0`–`10` (11) and `cheer` (trimmed to 1.6 s with a 150 ms fade) = 38
clips. **Not used:** the three ka-chow clips (Disney/Pixar movie quote, no
licence), `buzzer` (nothing in Kid Mode is ever wrong), `plus`/`minus`,
`engine`, the 2-second phonics questions (184 KB, and they ask questions a
toy cannot answer).

Clip ids are fixed:

```c
enum { CB_SPEECH_A = 0, /* … */ CB_SPEECH_Z = 25,
       CB_SPEECH_N0 = 26, /* … */ CB_SPEECH_N10 = 36,
       CB_SPEECH_CHEER = 37, CB_SPEECH_CLIPS = 38 };
```

Trim rule (identical in `kid_speech_measure.py` and `gen_speech.py`): decode with
ffmpeg straight to mono at the target rate, cut edges below −38 dB relative to
the clip peak, keep 8 ms before and 30 ms after. Source loudness (−20 LUFS) is
kept; no per-clip normalisation.

### Rate: 11,025 Hz

| Rate | ADPCM + table | Notes |
| --- | ---: | --- |
| 8,000 Hz | 65,310 B | loses 4–5.5 kHz: F/S, V/Z, B/D/P/T cues |
| **11,025 Hz** | **90,501 B** | keeps the band to 5.5 kHz; exactly ¼ of FS, so the upsampler is a fixed ¼ step |

Both fit the 102,400-byte data area. Letter names are the educational payload
and the letters that differ only in their fricative/burst (F/S, B/D/P/T/V/Z)
are what 8 kHz telephony is known to blur; the fricative band 4–5.5 kHz carries
1.4–5.1 % of the energy of those clips (measured) and 8 kHz removes it. The
longest word clip is W at 0.587 s. Listening A/B is attached to the task thread
(`speech-ab.wav`: each clip at 8 kHz, then 11.025 kHz, rendered through the
codec and the firmware's linear upsampler); Will has the final say, and 8 kHz
remains a one-line generator change if he prefers it.

### Store format `CBSP` v1 (flash 0xC2000–0xDBFFF, 26 × 4 KiB)

Former Felucca user-sample area (USR slot 2 began at 0xC8000). Kidboy (like ChordBoy) never
calls `smp_user_scan`, and FL_STORE_OK already admits the range. No other
object maps here (storage.c, banks.h, routing at 0xC0000/0xC1000 checked).

| Offset (from 0xC2000) | Field |
| --- | --- |
| 0x0000 | `"CBSP"` |
| 0x0004 | u16 version = 1 |
| 0x0006 | u16 clip count N (1..64; firmware plays ids < N) |
| 0x0008 | u32 sample rate = 11025 |
| 0x000C | u32 data length (≤ 102,400) |
| 0x0010 | u32 data CRC-32 (IEEE, `cb_record_crc`) |
| 0x0014 | u32 0 (reserved) |
| 0x0018 | N × { u32 data offset, u32 sample count } |
| 0x0018 + 8N | u32 header CRC-32 over bytes 0 .. 0x0017 + 8N |
| 0x1000 | data: per clip, IMA ADPCM from predictor 0 / index 0, low nibble first (`sampleio.ima_encode`), byte aligned |

All little-endian. Header sector 0xC2000 is written **last** (commit-last, like
storage.c). `gen_speech.py` asserts that the four bytes at absolute 0xC8000
(data offset 0x5000) are not `"FSMP"`, inserting one pad byte before the clip
that spans it if needed — belt and braces against Felucca's user-slot magic.
OTA updates write only [0, 0x93000), so the store survives firmware updates;
reinstalling stock V15 may not (re-upload).

### Upload: SysEx cmd 0x62 / reply 0x63

Same packed frame as the backup protocol (`F0 pack7(00 59 cmd len24 body chk) F7`,
OTA_FRAME_MAX 640 wire bytes, so 256-byte pages fit). The backup object
protocol (0x60) is unsuitable: it buffers whole objects in RAM with 16-bit sizes.
Felucca's SMP_* commands live in `editor.c`, which Kidboy does not compile.

| Op | Request body | Reply body | Rules |
| --- | --- | --- | --- |
| INFO | `00` | result, 0, state (0 empty, 1 valid, 2 writing), u16 N, u32 rate, u32 data length, u32 data CRC | always |
| BEGIN | `01`, u32 data length, u32 data CRC | result, 1 | CB_BUSY unless `cb_platform_quiet()` (no notes, drums, speech or audio), no held key/button, no song playing, no queued input/MIDI, no update request, no session restore and no backup lease; CB_INVALID if length > 102,400. Unbinds speech, erases the header sector, expects offset 0x1000 |
| WRITE | `02`, u32 offset, 1..256 data bytes | result, 2, u32 offset | offset relative to 0xC2000; data pages contiguous from 0x1000 in 256-byte steps (last may be short); a page starting a 4 KiB sector erases it first; after the data, the header pages at 0x000 and 0x100 |
| COMMIT | `03` | result, 3, u16 N | re-reads flash: header CRC, BEGIN length/CRC, data CRC; binds on success |
| ABORT | `04` | result, 4 | store stays empty |

A 10 s lease without traffic aborts. All flash work happens in the main-loop
SysEx handler, never in the ISR. Host tool `tools/kid_speech_upload.py`
reuses `kidboy_backup.py`'s transport/framing; ~360 round trips, a few seconds.
Task 2501 stages header WRITE pages in the existing backup scratch and validates
header + BEGIN length/CRC + data before COMMIT writes any header bytes, with the
magic page physically last. The general 64-clip format needs up to three header
pages; the 38-clip bank needs two. The speech dispatcher excludes backup while
this scratch is leased, and integration must poll the ten-second upload lease.
See [KID-SPEECH.md](KID-SPEECH.md) for the exact composition.

### Playback

A one-shot decoder mixes **after the master** in the existing
`FELUCCA_AUDIO_OBSERVE` hook (like Felucca's metronome click): DAC only, not
USB audio capture, no voice budget, scaled by `song.master_q12`, clamped to
±32767. 11,025 → 44,100 Hz by linear interpolation (Q16 step 16,384). New
clip replaces the playing one after a 64-sample ramp from its last output to zero;
stop and natural-end tails use the same ramp. The latest replacement wins without
extending an in-progress ramp. Missing/invalid
store: every call returns CB_UNAVAILABLE and Kidboy works silently (a one-time
"NO VOICE" toast at start-up).

Task 2501 measured the complete composed speech module at **+3,244 B app,
+96 B RAM, zero pool**, replacing the **2.5 KB code estimate** in §1. The
90,501 B asset measurement is exact. Speech uses 3,244 of the shared 14,000
code bytes (10,756 remain); the aggregate 44,000 B app / 1,024 B RAM gates
remain unchanged. No long CRC pass runs with audio IRQs disabled.

## 3. Songs

### Format

Ticks: **12 per quarter note** (1/16 = 3, 1/8 = 6, triplet 1/8 = 4, dotted 1/8 = 9,
1/4 = 12, dotted 1/4 = 18, 1/2 = 24, 1 = 48). Each song is a byte stream:

| Byte 0 | Args | Meaning | Time |
| --- | --- | --- | --- |
| 0x00–0x7F | dur (1..255 ticks) | melody NOTE, MIDI pitch = byte 0 | dur |
| 0x80 | dur | REST | dur |
| 0x81 | chord | accompaniment chord: low nibble root pitch class 0..11, high nibble `CB_MOD_*` bits; 0xFF = none | 0 |
| 0x82 | clip | SAY speech clip id | 0 |
| 0x83 | value | SHOW: 0x41–0x5A letter, 0x00–0x19 number 0..25 | 0 |

Zero-time events apply in order before the next timed event. There is no END
opcode; the index gives each length.

```c
typedef struct { uint16_t offset, length; uint8_t bpm, bar_ticks, pickup_ticks, flags; } cb_kid_song_t;
#define CB_KID_SONG_CHEER 1u     /* flags: cheer clip after the last note */
#define CB_KID_SONG_COMPOUND 2u  /* flags: 6/8, the beat is a dotted quarter (18 ticks), else 12 */
extern const cb_kid_song_t cb_kid_songs[CB_KID_SONG_RECORDS];
extern const uint8_t cb_kid_song_data[];
extern const char cb_kid_song_titles[CB_KID_SONG_RECORDS][24];
```

`bpm` is quarter-note BPM (6/8 at ♩. = 72 is stored as 108). `bar_ticks`: 4/4 48,
3/4 36, 6/8 36, 2/4 24. `pickup_ticks` delays the first downbeat. Example, first
bar of Twinkle (C major, 4/4): `81 00  3C 0C 3C 0C 43 0C 43 0C` (10 bytes).

### Readable source `banks/songs.json`

```json
{ "format": 1, "songs": [
  { "pad": 0, "title": "TWINKLE TWINKLE", "meter": "4/4", "bpm": 100, "pickup": "0",
    "cheer": false, "source": "French melody 1761; words Jane Taylor 1806; public domain",
    "melody": "C4 C4 G4 G4 | A4 A4 G4/2 | F4 F4 E4 E4 | D4 D4 C4/2 | …",
    "chords": "C | F C | F C | G C | …" },
  { "special": "abc", … }, { "special": "count", … } ] }
```

Melody tokens: `PITCH OCT [/DUR][.][t]` with DUR ∈ {1,2,4,8,16}, default quarter;
`r/DUR` rest; `{say:A}` `{say:7}` `{say:cheer}` `{show:A}` `{show:#7}`; `|` is a
checked bar line. Chord tokens per bar split the bar evenly unless suffixed
`/DUR`; symbols are root (`C`, `C#`, `Db` …) + `""`, `m`, `7`, `maj7`, `m7`, or `-`.
`gen_songs.py` writes the checked-in
`firmware/chordboy/kid_songs_data.h`; `--check` rejects drift and runs from
`tools/build.py generate()`. It asserts: 27 distinct pads + `abc` + `count`;
every bar sums to the meter (pickup and a final bar that completes it allowed);
chord track length = melody length; melody 55..84; titles ≤ 23 printable ASCII;
data ≤ 6,144 B.

### Player (pure, audio control boundary)

Runs in `cb_app_control()` at the audio control boundary, driven by the **raw
block frame count**; Kidboy ignores MIDI clock, so songs never wait for one.
32-bit math only. Tick accumulator: `acc += frames * bpm * speed% * 12 / 100`;
a tick passes each `acc ≥ 44,100 × 60`.

- Melody: velocity 100; released at `dur − max(1, dur/8)` ticks.
- Accompaniment: the close root-position voicing of the chord quality
  (`cb_kid_quality[16]` in `kid_songs.c`: root 48 + pitch class, intervals of
  `""`, `m`, `7`, `maj7`, `m7`, …), keep the lowest `max_harmony` notes,
  velocity 64; struck on each chord event and re-struck on every downbeat; the
  old chord is released one tick before the re-strike. (Until task 2507 this
  called ChordBoy's chord core with CB_CLOSE / octave 0 / spread 0 /
  inversion 0, which yields exactly these notes; the song WAVs are unchanged.)
- Owners: melody `owner_base`, harmony `owner_base+1..+3`; integration passes
  `owner_base = 24` (panel owners 24..27 of `cb_output_sink()`; a key press on
  LETTERS/NUMBERS/PIANO stops any song before it sounds).
- Sound change mid-song: no panic. The new patch crossfades in
  (`cb_platform_note` already defers notes during the fade); the player keeps
  sending its own note-offs. After a real PANIC call `cb_kid_song_forget()`.

## 4. Song list (27 + 2)

Kidboy is a private build, so since task 2540 (Will: "public domain doesn't
really matter") the roster also carries well-known modern or doubtful-PD kids'
songs. White keys carry the best known. Pad 0 = F3 (leftmost) … pad 26 = G5 (rightmost white key).

| Pad | Key | Title | Meter | BPM | Source |
| ---: | --- | --- | --- | ---: | --- |
| 0 | F3 | TWINKLE TWINKLE | 4/4 | 100 | French tune 1761, J. Taylor 1806 |
| 1 | F#3 | LIFE IS A HIGHWAY | 4/4 | 104 | T. Cochrane 1991 (Cars); Hooktheory chorus |
| 2 | G3 | OLD MACDONALD | 4/4 | 120 | traditional, printed 1917 |
| 3 | G#3 | THREE BLIND MICE | 6/8 | 108 | Ravenscroft 1609 |
| 4 | A3 | MARY HAD A LITTLE LAMB | 4/4 | 112 | S. J. Hale 1830, L. Mason tune |
| 5 | A#3 | FIVE LITTLE DUCKS | 2/4 | 100 | traditional; Beth's Notes transcription; two verses |
| 6 | B3 | HAPPY BIRTHDAY | 3/4 | 100 | Hill sisters' tune 1893; PD (2015 ruling, 2016 settlement) |
| 7 | C4 | ROW YOUR BOAT | 6/8 | 120 | 1852 |
| 8 | C#4 | DOWN BY THE BAY | 4/4 | 150 | traditional, as sung by Raffi; Singable Songbook (1980) |
| 9 | D4 | ITSY BITSY SPIDER | 6/8 | 110 | traditional, printed 1910 |
| 10 | D#4 | TEN IN THE BED | 2/4 | 116 | traditional; Beth's Notes transcription; two verses |
| 11 | E4 | JINGLE BELLS | 4/4 | 132 | J. Pierpont 1857 (chorus) |
| 12 | F4 | LONDON BRIDGE | 4/4 | 112 | traditional, 18th c. |
| 13 | F#4 | FRERE JACQUES | 4/4 | 100 | traditional, 18th c. |
| 14 | G4 | BINGO | 4/4 | 120 | traditional, c. 1780 |
| 15 | G#4 | HUMPTY DUMPTY | 6/8 | 100 | J. W. Elliott 1870 |
| 16 | A4 | IF YOU'RE HAPPY | 4/4 | 116 | traditional; P. Hardy tunebook |
| 17 | A#4 | THE ANTS GO MARCHING | 6/8 | 132 | "When Johnny Comes Marching Home" 1863 |
| 18 | B4 | I'M A LITTLE TEAPOT | 4/4 | 100 | Sanders/Kelley 1939; P. Hardy tunebook |
| 19 | C5 | WHEELS ON THE BUS | 4/4 | 120 | V. Hills 1939 (verse 1) |
| 20 | C#5 | A-TISKET A-TASKET | 4/4 | 116 | traditional; Musica Viva transcription |
| 21 | D5 | BABY BELUGA | 4/4 | 112 | Raffi and D. Pike 1980 (verse, chorus, ending) |
| 22 | D#5 | ODE TO JOY | 4/4 | 112 | Beethoven 1824 (theme) |
| 23 | E5 | I LIKE TO MOVE IT | 4/4 | 120 | Reel 2 Real 1993 (chant hook, G minor, by ear) |
| 24 | F5 | THIS OLD MAN | 4/4 | 116 | traditional, printed 1906 (verse 1) |
| 25 | F#5 | MONSTERS, INC. | 4/4 | 110 | R. Newman 2001 main title, simplified from Hooktheory |
| 26 | G5 | ROCK-A-BYE BABY | 3/4 | 88 | E. Crockett tune 1886 |
| — | LETTERS pad 26 | ABC SONG | 4/4 | 100 | C. Bradlee 1835 (Twinkle tune); `{show}` per letter; cheer |
| — | NUMBERS pad 26 | COUNT TO 25 | 4/4 | 100 | original (Will / Kidboy): `{say:n}{show:#n}` + rising C-major note per number (degree n mod 15 from C4), two numbers a bar, 0–25; cheer |

Songs are one verse/chorus (the two counting songs play two verses), melody in
a child-friendly key (C, F or G; I LIKE TO MOVE IT is G minor), range G3–C6.
**Swapped out in task 2540:** Yankee Doodle, She'll Be Coming Round the
Mountain, Ring Around the Rosie, The Muffin Man, Skip to My Lou, Oh Susanna,
Pop Goes the Weasel, Hickory Dickory Dock, The Farmer in the Dell, then
Hot Cross Buns and Brahms' Lullaby (for Life Is a Highway and Monsters, Inc.); Frère
Jacques and Humpty Dumpty moved to black keys so the requested songs get white
ones. **Benched, clear PD** (for a
possible future data-only "SONGS 2" card): Baa Baa Black Sheep (same tune as
Twinkle/ABC), Hush Little Baby, Alouette, Camptown Races, Polly Wolly Doodle,
Michael Row the Boat Ashore, Do Your Ears Hang Low, Shoo Fly, Jack and Jill,
Sing a Song of Sixpence, Old King Cole, Rain Rain Go Away, Head Shoulders
Knees and Toes.

## 5. Controls

| Control | Action |
| --- | --- |
| PRESETS wheel | Card: SONGS → LETTERS → NUMBERS → PIANO (wraps). Stops everything, loads the card's button kit; card splash 1.2 s |
| SELECT wheel | Sound (table below, wraps); a playing song continues on the new sound |
| MASTER pot | Volume, unchanged |
| K1 | Song speed 50–150 % in 10 % steps (default 100 %), also pacing the NUMBERS dot count; toast "SPEED 80%" for 1.5 s |
| K2–K4, ALGORITHM | Ignored |
| 12 buttons | Drums, every card, in that card's kit (table below); never a page or setting |
| OCT− or OCT+ | Stop everything (song, speech, notes, drums). Both together: the input layer's PANIC, which is the same stop (held any length, nothing else; never UBOOT) |
| MIDI in (USB/TRS, any channel) | Plays the current sound; sustain/bend/CC as Felucca; MIDI clock and transport ignored |
| MIDI out (USB) | Song, letter, number and piano notes on channel 1 (they are panel owners); drums and speech are local only |

There is nothing else: no Options, FX, sound editor/browser, banks, sequencer,
routing, arp/strum or save/restore gesture exists in this firmware, and taps
or holds of any button only play its drum. Every event crosses the audio
control boundary through the bounded input queue (`cb_kid_event`); a queue
overflow becomes a PANIC that also recovers lost releases.

### Cards (27 keys)

| Card | Key press | Key release | Pad 26 |
| --- | --- | --- | --- |
| SONGS | Play that song; same pad again = stop; another pad = switch | — | song 26 |
| LETTERS | Pads 0–25 = A–Z: XL glyph in its note's colour, alphabet strip highlight, speech clip, note C-major degree (i mod 15) from C4, velocity 80, 500 ms | — | ABC SONG |
| NUMBERS | Pads 0–25 = that number: XL numeral, speech for every number (0–10 from the external bank, 11–25 built into the app, task 2540), then dots light one per 150 ms starting 400 ms after the press (both scaled by K1 speed: ×100/speed), each with a note C4 D4 E4 F4 G4 by column (last dot velocity 120) | — | COUNT TO 25 |
| PIANO | The key's real pitch (MIDI 53 + pad), velocity 100; XL note name with `#` sharps in its pitch-class colour; keyboard strip | note off | a key like the others |

PIANO plays real pitches on purpose: the white keys are a C major scale and the
black keys are exactly the pentatonic, so the toy teaches the real keyboard.
On LETTERS, NUMBERS and PIANO any key press stops a running song first; a new
speech clip replaces the old one.

### Sounds (SELECT)

| # | Name shown | Engine / preset (expected name) | Max harmony |
| ---: | --- | --- | ---: |
| 0 | PIANO | SAMPLE 4 / 0 `PIANO` | 3 |
| 1 | MUSIC BOX | FM6 12 / 1 `BELL` | 3 |
| 2 | MARIMBA | FM6 12 / 5 `MARIMBA` | 3 |
| 3 | ORGAN | WHEEL 7 / 0 `FULL ORGAN` | 3 |
| 4 | FLUTE | SAMPLE 4 / 2 `FLUTE` | 3 |
| 5 | ROBOT | LOFI 3 / 2 `ARP 8BIT` | 3 |
| 6 | CHOIR | VOICE 5 / 0 `CHOIR AAH` | 2 |
| 7 | KALIMBA | PHYS 9 / 4 `KALIMBA` | 2 |
| 8 | STRINGS | ANALOG 0 / 11 `STRINGS` | 3 |
| 9 | SAX | SAMPLE 4 / 3 `SAX` | 3 |
| 10 | EL PIANO | FM6 12 / 0 `TINE EP` | 3 |
| 11 | SOFT KEYS | ANALOG 0 / 5 `SINE KEY` | 3 |
| 12 | JAZZ ORGAN | WHEEL 7 / 1 `JAZZ PERC` | 3 |
| 13 | HARP | PHYS 9 / 8 `HARP` | 2 |
| 14 | SOFT PAD | ANALOG 0 / 1 `SOFT PAD` | 3 |
| 15 | DREAM PAD | FM6 12 / 4 `PAD` | 3 |
| 16 | CLOUD PAD | GRAIN 8 / 0 `CLOUD PAD` (granular over the built-in FLUTE set) | 2 |

Sounds 10–16 (classic keys and pads) were added in task 2540 and appended, so
a saved sound index keeps its sound.

All are poly factory presets. A host test asserts each expected name, so a
Felucca merge that reorders presets fails loudly. Max harmony keeps melody +
chord inside VOICE (4), PHYS (3) and GRAIN (3) engine caps; drums share the 8-voice budget
and are released immediately, so the allocator steals them first.

### Drums (Felucca DRUM engine, part 1, zero flash)

Each card has its own button kit (task 2540), one of the DRUM engine's four
factory presets, loaded by `cb_platform_drum_kit()` whenever the card changes
(PRESETS, boot, restore). The kit follows the card, so nothing new is saved.

| Card | Kit |
| --- | --- |
| SONGS | `DRUM KIT` (STD: toms, congas, claves, cowbell) |
| LETTERS | `PERC KIT` |
| NUMBERS | `TIGHT KIT` |
| PIANO | `DEEP KIT` |

The model kits (DEEP/TIGHT/PERC) play every GM note on its lane's own piece,
so a button keeps its lane (kick, snare, hats, clap, toms, rim, bell) in every
kit and only the sound changes. Physical rows: top FX SEL ENV LFO EDIT GLO,
bottom HOME SAVE ARP SEQ PLAY REC. GM notes and lanes below are the STD kit's.

| Button | GM note | Sound | | Button | GM note | Sound |
| --- | ---: | --- | --- | --- | ---: | --- |
| FX | 45 | LOW TOM | | HOME | 36 | KICK |
| SEL | 50 | HIGH TOM | | SAVE | 38 | SNARE |
| ENV | 63 | HIGH CONGA | | ARP | 42 | CLOSED HAT |
| LFO | 64 | LOW CONGA | | SEQ | 46 | OPEN HAT |
| EDIT | 75 | CLAVES | | PLAY | 39 | CLAP |
| GLO | 56 | COWBELL | | REC | 49 | CRASH |

Velocity 110 for kick/snare/clap, 96 others. STD kit lanes: congas share the
TOM lane, claves the RIM lane, cowbell/crash the BELL lane (mono per lane: a hit
chokes its lane-mate; a closed hat chokes the open hat). Part 1 reverb send 10,
level 96 to start; tune on the speaker at the install task so a kick does not bury the melody. Non-drum SFX on part 2
(NOISE engine ARCADE/RAIN) is **deferred**: not needed for "soooo simple", and
it would add CPU and a third part to tune.

## 6. Persistence, boot and safety

- **Boot**: Felucca splash (1.2 s: KIDBOY logotype, `KIDBOY 0.1`, the Felucca and
  voice credits) → the card splash of the restored card (1.2 s) → that card.
  There is no other start screen. Drums are enabled on part 1 and the restored
  sound is loaded on part 0 before the first draw. If the speech store is
  missing or invalid the first screen toasts "NO VOICE" once.
- **Session record**: Kidboy's own 16-byte `KBS1` record (card, sound, speed,
  CRC-32) in the Felucca autosave pair 0xE5000/0xE6000, written only when the
  toy is quiet ([PERSISTENCE.md](PERSISTENCE.md)). Volume is the MASTER pot and
  is not stored. An invalid or missing record boots SONGS / PIANO / 100 %.
  *Changed from the 2498 design* ("nothing kid-side is persisted, always start
  on SONGS"): task 2507 asked for a persistent session; the Yoto-like
  predictability now comes from waking up exactly where the child left it.
- **ChordBoy's data**: Kidboy never reads, writes or erases ChordBoy's `CBKB`,
  `CBS1`, `CBO1`, `CBSQ`, `CBRT`, `CBUS` objects or its user patch banks; the
  storage adapter admits only the KBS1 object, and the backup protocol refuses
  ChordBoy's ids. Flashing back to ChordBoy restores Will's keys. The `CBC`
  panel calibration record is shared, byte-compatible.
- **UBOOT**: no button gesture reaches it. ChordBoy's both-OCT 5 s hold and its
  "HOLD: UBOOT UPDATE" banner are removed from `boot.c`; both OCT is a stop.
  The HAL has no button gesture (`hal/` only implements `fm1_enter_uboot`).
  Kept, because they are not toddler-reachable: the USB SysEx UBOOT request
  (soft key) and the boot guard's two-failed-boots UBOOT.
- **Power-on calibration** (raw OCT− + OCT+ at power-on) is the recovery path for
  wrong button labels, so it stays — but it needs the raw pair held **3 s** from
  the end of the boot scan, with a countdown on the boot screen; a shorter hold
  boots normally.
- **Backup**: `tools/fm1_install.py --backup/--restore` moves the KBS1 record
  (object 64) over SysEx; a restore stops everything and applies the card,
  sound and speed at the control boundary.

## 7. Screens

240 × 240, drawn as eight 32-row strips (render.c `CB_STRIP_H`); a strip is sent
only when its pixels changed. Every view shares:

- **Top bar** y 0–23: four card pips (8 px dots, x 8/20/32/44, y 8; current white,
  others RGB 60,60,75); sound name in face M, right-aligned to x 232, CB_MINT.
- A plain CB_BG background. There is no mode label or grown-up hint (there is no
  mode to leave) and no Color Splash atmosphere.
- Colours: pitch-class colours are render.c's `cb_kid_notes[12]`.

| View | Content (y 24–222) |
| --- | --- |
| Boot splash (1.2 s, Felucca's display start) | orbit curves, the Todo Boy splash player at 2×, the `KIDBOY` 6×8 logotype at 3× (x 58, y 14), captions `KIDBOY 0.1` and `Felucca 1.6.1 · voices elevenlabs.io` in the 6 px pixel font at y 201/218 (the on-device credit the voice licence asks for) |
| Card splash (1.2 s after PRESETS, and after boot) | card icon 40×40 at 2× (80–160, 40–120) in a CB_BLUE rounded frame; card name pixel face 3× centred y 132; four pips y 178 |
| SONGS idle | Todo Boy idle/blink at 2× centred |
| SONGS playing | Todo Boy play/bob at 2× (x 82, y 30), alternating frames on `beat`; title face M centred, up to two lines at y 160/178 (wrap at a space); sounding-key lights y 196–200; progress bar x 20–220, y 206, 6 px, CB_MINT on RGB 40,40,55 |
| LETTERS | XL glyph centred, ink top y 42, colour = pitch class of its note; alphabet strip y 188: 26 cells × 9 px from x 3, face S, current cell filled with that colour, others CB_GREY |
| NUMBERS | XL numeral centred, ink top y 29, white; 5 × 5 dot grid at x 81 + 18c, y 128 + 18r: lit dots 13 px in column colours C D E F G, unlit 5 px RGB 50,50,65 |
| PIANO | XL note name centred, ink top y 42, pitch-class colour; 27-key strip y 176–214 (16 white × 14 px from x 8; black 8 px wide, 24 px tall), pressed keys in their colour |
| Speed toast | "SPEED 80%" face M in the standard toast box for 1.5 s |
| Notice toast | "NO VOICE" (missing store, at boot) or "RESTORED" (USB session restore), pixel face 2× in the toast box for 1.5 s |

New assets: face **X** in `gen_aa_font.py`'s `inter-tight` preset: weight 700,
120 px, **one phase** (`gfx.c` handles `psh = 0` at the rounded pen),
`0-9` + extras `A-Z`, Huffman-coded (19,437 B on macOS, 19,814 B on the
Lenovo; generator enforces the 20,035 B allowance; cap height 88 px, widest
glyph 120 px, "25" ≈ 156 px). The sharp is the existing audited pixel glyph at
10× beside the XL letter (no flats in the snapshot contract). Card names use
the pixel face at 3× (21 px capitals): face L was not otherwise
linked on device, and using it for these labels alone added about 7 KB. Face L gains `Z` (card/sound names never need
more). Four card icons in the Todo Boy pixel style (`assets/chordboy/kid-songs.txt`,
`kid-letters.txt`, `kid-numbers.txt`, `kid-piano.txt`, 40×40, 16-colour) via
`tools/pixelart.py` into `art.h`. The kid SONG key lights fold pitches outside F3–G5 by octaves into that range;
`owned_pitch_bits` supplies these lights.
Kid mascot frames use snapshot `beat` (low bit selects bob or blink); no live
player state is read. The views never draw outside their strip and keep a
letter/number change ≤ 8 strips (one full frame, ≈ 80 ms); idle SONGS sends only
the mascot strips on a blink, and nothing between beats.

## 8. Interfaces (header level)

Function signatures, constants and `kid_screen.h` are binding; player/struct
fields are indicative (keep `sizeof(cb_kid_song_player_t)` ≤ 96 B). All
`cb_result_t` codes come from `types.h`. The app-slot directory keeps its
inherited name `firmware/chordboy/`.

### `firmware/chordboy/kid_songs.h` (2499)

```c
#include "types.h"
#define CB_KID_SONG_PADS 27u
#define CB_KID_SONG_ABC 27u
#define CB_KID_SONG_COUNT10 28u
#define CB_KID_SONG_RECORDS 29u
#define CB_KID_TICKS_PER_QUARTER 12u
/* cb_kid_song_t, cb_kid_songs[], cb_kid_song_data[], cb_kid_song_titles[] as §3 */
typedef struct {
    void *context;
    void (*say)(void *, uint8_t clip);          /* SAY event */
    void (*show)(void *, uint8_t value);        /* SHOW event */
    void (*beat)(void *, uint8_t beat_in_bar);  /* every 12 ticks, 18 when CB_KID_SONG_COMPOUND */
    void (*done)(void *, uint8_t song, uint8_t cheer); /* after the last release */
} cb_kid_song_hooks_t;                          /* any hook may be 0 */
typedef struct {
    cb_note_sink_t sink; cb_kid_song_hooks_t hooks;
    cb_owner_t owner_base; uint8_t max_harmony, speed, playing, song;
    uint16_t pos, elapsed, total;               /* byte cursor, ticks done, ticks in song */
    uint32_t acc;                               /* tick accumulator */
    uint16_t wait, melody_off_at;               /* ticks to next event, melody release */
    uint8_t melody, chord_root, chord_mods;     /* sounding melody pitch or 255 */
    cb_notes_t harmony;                         /* sounding chord notes */
} cb_kid_song_player_t;
void cb_kid_song_init(cb_kid_song_player_t *, const cb_note_sink_t *,
                      const cb_kid_song_hooks_t *, cb_owner_t owner_base, uint8_t max_harmony);
cb_result_t cb_kid_song_start(cb_kid_song_player_t *, uint8_t song); /* stops the current one; first event now */
void cb_kid_song_stop(cb_kid_song_player_t *);       /* releases its notes through the sink */
void cb_kid_song_forget(cb_kid_song_player_t *);     /* PANIC dropped the notes: forget, keep playing */
void cb_kid_song_set_speed(cb_kid_song_player_t *, uint8_t percent);   /* 50..150 */
void cb_kid_song_set_harmony(cb_kid_song_player_t *, uint8_t max);     /* 0..3, applies at next chord strike */
void cb_kid_song_advance(cb_kid_song_player_t *, uint32_t frames);     /* raw 44.1 kHz frames */
uint8_t cb_kid_song_progress(const cb_kid_song_player_t *);            /* 0..255 */
```

### `firmware/chordboy/kid_drums.h` (2500)

```c
#include "types.h"
#include "input.h"
extern const uint8_t cb_kid_drum_note[CB_BUTTON_COUNT];     /* GM note, 0 = not a drum (OCT) */
extern const uint8_t cb_kid_drum_velocity[CB_BUTTON_COUNT];
extern const char cb_kid_drum_name[CB_BUTTON_COUNT][12];
cb_result_t cb_platform_drum_enable(uint8_t on); /* control boundary: on = DRUM KIT on part 1, unmuted;
                                                    off = part 1 all off and muted (today's state) */
cb_result_t cb_platform_drum_kit(uint8_t kit);  /* control boundary (2540): DRUM preset 0..3 into the
                                                    enabled part; level/reverb kept; else CB_INVALID */
void cb_platform_drum(uint8_t note, uint8_t velocity); /* control boundary; one-shot: on + immediate off;
                                                          ignored while disabled */
uint8_t cb_platform_drum_active(void);           /* any part-1 voice sounding (quiet detection) */
```

`kid_drums.c` is a composition file included after `sound.c` (it uses `trk[1]`,
`trk_note_on/off`, `ENGINES`, `TP`). `sound.c`'s PANIC also clears part 1's
voices: Felucca's `trk_all_off` releases keys but intentionally does not stop
DRUM one-shots. Part 0's release/crossfade path is unchanged. The starting drum
level is 96 (normal default 104), reverb 10, all other sends zero; the install task tunes
the balance on the speaker. Disable/PANIC stops drum voices immediately;
shared FX tails decay normally, preserving part 0's sound.

### `firmware/chordboy/speech.h` (2501)

```c
#include "types.h"
/* clip ids as §2 */
#define CB_SPEECH_BASE 0xC2000u
#define CB_SPEECH_SIZE 0x1A000u
#define CB_SPEECH_DATA_MAX 102400u
cb_result_t cb_speech_bind(const uint8_t *store, uint32_t capacity); /* main loop: validate; OK binds,
                                    else unbinds (CB_UNAVAILABLE erased, CB_INVALID bad CRC/field) */
void cb_speech_unbind(void);                          /* main loop, under cb_platform_lock */
uint8_t cb_speech_ready(void);
uint8_t cb_speech_clips(void);                        /* N, 0 when unbound */
cb_result_t cb_speech_play(uint8_t clip);             /* control boundary; replaces the current clip */
void cb_speech_stop(void);                            /* control boundary; 64-sample fade */
uint8_t cb_speech_busy(void);
void cb_speech_render(int32_t *out, uint32_t n, int32_t master_q12); /* audio ISR, stereo Q15 after master */
#define CB_SPEECH_GAIN_Q12 3072  /* starting point; tuned on the speaker at install */
/* speech_upload.c (device composition): */
uint8_t cb_speech_command(uint8_t cmd, const uint8_t *p, uint32_t n); /* 1 if cmd 0x62 handled */
```

### `firmware/chordboy/kid_screen.h` (2502; `exit_tenths` removed in 2507)

```c
#ifndef CHORDBOY_KID_SCREEN_H
#define CHORDBOY_KID_SCREEN_H
#include <stdint.h>
typedef enum { CB_KID_SONGS, CB_KID_LETTERS, CB_KID_NUMBERS, CB_KID_PIANO, CB_KID_CARDS } cb_kid_card_t;
#define CB_KID_SOUNDS 17u
#define CB_KID_GLYPH_NONE 255u
typedef struct {
    uint8_t card, card_splash, sound, playing;      /* playing: song running */
    uint8_t key;                                    /* last pad, 255 none */
    char glyph[3];                                  /* "A", "25", "F#", "" */
    uint8_t glyph_color;                            /* pitch class 0..11, CB_KID_GLYPH_NONE = white */
    uint8_t dots_total, dots_lit;                   /* NUMBERS 0..25 */
    uint8_t letter;                                 /* alphabet strip 0..25, 255 none */
    uint8_t beat, progress;                         /* beat counter (wraps), 0..255 */
    uint8_t speed, speed_toast, voice_ok;           /* speed percent/10 (5..15) */
    uint32_t piano_keys;                            /* PIANO: held pads */
    char title[24], sound_name[12];
} cb_kid_screen_t;
#endif
```

`screen.h`'s `cb_screen_t` is the whole snapshot: `notice_id`, `toast`,
`active`, `revision`, `held_pads`, `owned_pitch_bits[16]`, `message[48]` and
`kid`. `render_kid.c` (included from `render.c`) draws from it alone; it never
computes state. (Task 2507 removed `exit_tenths`: there is no exit gesture.)

### `firmware/chordboy/kid.h`, `app.h`, `kid_store.h` (task 2507)

```c
/* kid.h: the application (implemented in app.c) */
#define CB_KID_OWNER_BLIP 1u  /* LETTERS note and NUMBERS dot notes */
#define CB_KID_OWNER_SONG 24u /* song melody 24, harmony 25..27; PIANO uses pad + 1 */
typedef struct { uint8_t engine, preset, harmony; char name[11]; } cb_kid_sound_t;
extern const cb_kid_sound_t cb_kid_sounds[CB_KID_SOUNDS];   /* §5 table */
uint8_t cb_kid_event(const cb_event_t *, uint32_t ms); /* control boundary: 1 = consumed */
void cb_kid_snapshot(cb_kid_screen_t *);           /* control boundary or under the lock */
uint8_t cb_kid_calibration(uint8_t both, uint32_t held_ms); /* 0 boot, 1 keep waiting, 2 calibrate */
/* app.h: the platform seam */
void cb_app_init(void);                            /* after cb_sound_init and the speech bind */
void cb_app_control(uint32_t frames, uint32_t ms); /* events_block: raw frames, input queue, timers */
void cb_app_service(uint32_t ms);                  /* main loop: quiet KBS1 save */
void cb_app_screen(cb_screen_t *);                 /* coherent snapshot copy */
/* kid_store.h: KBS1 (PERSISTENCE.md) */
#define CB_STORE_KID 64u
typedef struct { uint8_t card, sound, speed; } cb_kid_session_t;
cb_result_t cb_kid_session_encode(const cb_kid_session_t *, uint8_t *, uint32_t);
cb_result_t cb_kid_session_decode(cb_kid_session_t *, const uint8_t *, uint32_t);
cb_result_t cb_kid_session_load(cb_kid_session_t *);  /* defaults unless OK */
cb_result_t cb_kid_session_save(const cb_kid_session_t *);
```

`platform.h` is the Felucca control boundary: `cb_platform_sound(engine,
preset)` loads a factory poly preset through Felucca's crossfade (notes are
deferred while it runs), `cb_platform_quiet()` counts part-0 voices, part-1
drums, speech and audio activity, `cb_platform_silence()` drops both parts.
`output.h` owns note claims: `cb_output_sink()`, `cb_output_midi()`,
`cb_output_panic()`, `cb_output_pitches()`.

## 9. Composition

`firmware/chordboy/firmware.c` includes, in order: Felucca core/engines/voice/FX/
USB/UART, `input.c`, `output.c`, `kid_store.c`, `kid_songs.c`, `speech.c`,
`app.c`, `sound.c`, `kid_drums.c`, `clock.c` (the control block), Felucca
audio/panel, `display.c` (+ `render.c`, `render_kid.c`), then on the device the
Felucca store, `backup.c`, `speech_upload.c` (its dispatcher is
`FELUCCA_APP_SYSEX`: speech 0x62 or backup 0x60), `ota.c`, `update.c`,
`master.c`, `boot.c` and `storage_adapter.c`. `sound.c`'s
`FELUCCA_AUDIO_OBSERVE` hook mixes speech after the master (DAC only) and feeds
quiet detection. `clock.c` runs `cb_app_control(n, fm1_ms)` on every audio
control block with the raw frame count, then the engines, the deferred notes
and the MIDI out spool; MIDI clock bytes are dropped. `boot.c` binds the speech
store before audio starts and polls the backup and upload leases.

The host/WASM shell (`web/emu/chordboy_web.c`) compiles the same composition
without flash/OTA, calls the observe hook after each mix and can load
`assets/speech/speech.cbsp` into a buffer before boot (`web_speech_bind`).

## 10. Test plans

Module suites from tasks 2499–2502 stay (KID-SONGS/DRUMS/SPEECH/SCREENS.md);
`tools/chordboy_tests.sh` runs all of them plus the app suite:

- **App** (`tests/kid_app_test.c`, real host composition and DSP, input through
  the emulator's calibrated panel path): the seventeen sound names and engine caps;
each card's distinct button kit, also after a power cycle; KBS1 layout, CRC,
  every-byte corruption and ranges; boot defaults, own record only (any other
  object id fails the test), quiet autosave and its guards (song playing, key
  held, refused write), power-cycle restore, corrupt record, no-voice boot;
  PRESETS card wrap and stop, SELECT sounds keep a song, K1 speed clamp and
  toast, K2–K4/ALGORITHM ignored; SONGS 27 songs, same key stops, another
  switches, natural end, owner 24; LETTERS A–Z glyph/colour/note/500 ms/speech,
  Q, ABC song and key-stops-song; NUMBERS dot timing and column notes, 7,
  speech for all 0–25 (built-in 11–25 ending by itself), COUNT TO 25 saying 2, 17 and 25; PIANO 27 real pitches on/off, names, chords;
  12 drums on every card with taps and long holds doing nothing else; OCT− and
  OCT+ stop song/speech/notes/drums; both-OCT PANIC held 10 s; queue-overflow
  PANIC recovering releases; MIDI in plays, clock/transport ignored, channel-1
  out for key notes only; quiet detection with drums and speech; the backup
  protocol (read, restore applied at the control boundary, ChordBoy ids 0–31
  refused, busy/CRC/invalid guards); the calibration gate.
- **Installer and tools**: identity/USB strings/package marker, no UBOOT button
  path in `boot.c`, fake-backend discovery (`tests/chordboy_identity_test.py`);
  `tools/kidboy_backup.py` against a fake device (`tests/kidboy_backup_test.py`).
- **WASM scenario** (`tests/kid_emu_scenario.json`, `tools/chordboy_capture.mjs`):
  boot → card picker → TWINKLE → drums over it → letter Q → number 7 → piano,
  with probe assertions, PNGs and `build/kid/scenario/scenario.wav` (speech
  included).
- **Release toddler stress** (task 2508): `kid_app_test.c` adds 2,400 dense
  native bursts, sound/speed spinning during a song, held-key card changes,
  incremental-vs-fresh LCD pixels, quiet recovery and saved-record reboot.
  `tests/kid_toddler_scenario.json` replays 480 dense bursts through WASM and
  checks every pitch is unowned after each stop; the host runner includes it.
  `tests/kid_release_demo.json` renders the 36.9 s A B C / 1 2 3 demo.
- **Device build**: `tools/remote_build.sh` gates; the full inherited Felucca
  suite through `tools/host_tests.sh` (BUDGETS.md).

### Device acceptance checklist (install task)

1. Fresh ChordBoy backup with chordboy-firmware's tool; install Kidboy; the
   device returns as `FM-1_938`, splash **KIDBOY 0.1**, port **KIDBOY FM-1**.
2. Upload the speech store (nothing held, no song); INFO reports valid, N = 38,
   rate 11,025, CRC matching `assets/speech/speech.cbsp`.
3. Boot goes splash → SONGS card. Change card, sound and speed, wait a few quiet
   seconds, power-cycle: the same card, sound and speed come back.
4. Each card: every key does its thing; all 27 songs recognisable on PIANO and
   two other sounds; ABC and COUNT end with the cheer.
5. All 12 drum buttons sound during a song; no stuck notes after mashing for
   30 s; OCT− and OCT+ each stop everything.
6. Speech intelligible on the speaker at mid volume for A–Z and 0–25
   (B/D/P/T/V/Z and F/S especially); balance against the melody and drums
   acceptable (tune drum level / speech gain if not).
7. Both OCT held 10 s: stop only, no UBOOT, no warning text. Calibration needs
   the 3 s power-on hold.
8. Stress: CHOIR + song at 150 % + drum mashing, then rapid card changes into
   letter speech (changing card stops the song) — no dropouts, no reset.
9. Reinstall the ChordBoy package: Will's keys, banks and sounds are intact.
   Reinstall Kidboy: its session is intact.
10. Record both package SHA-256s and the store CRC in the install thread.
