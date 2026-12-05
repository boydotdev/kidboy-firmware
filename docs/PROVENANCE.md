# Kidboy 0.1 provenance

Platform source comes only from **Felucca 1.6.1 (`a53ecf4`)**, with its unchanged
MIT engine submodule `c46e0086f69bdc26df1cd144dca9e683cc4531dd`. All original
SPDX/copyright notices remain; LICENSE is unchanged GPL version 3 text. New
application work is Copyright (C) 2026 ChordBoy contributors (the same people
write Kidboy), GPL-3.0-only. Component licences are in LICENSING.md.

Kidboy was forked from chordboy-firmware `4cdb22e` on 2026-10-17 (task 2496).
Task 2507 deleted the ChordBoy performance application (chord core, motion,
sequencer, banks and factory banks, FX/patch pages, user patches, Options,
routing, adult views, Color Splash, the illustrated guide, deskmat and release
records) and their tests and tools; history before the fork is shared and is
described below as it happened. Task 2507 reused ideas and some code from one
commit only, `996fb5e` (task 2503's Kid Mode integration on the shared
ancestor): the card/key/button mapping, NUMBERS dot timing and boot gates in
`app.c` and `boot.c`.

## Independent application and permitted references

The ownership layer, input layer, kid app, persistence adapter, pixel renderer,
backup protocol and tests were written in this repository's lineage.
No legacy application code, prose, tables, renderer, emulator, installer or
manager was imported. Requirements were read only from the permitted
`task/2436-polish:CHORDBOY.md` and `docs/guide/` in the old local repository.
Will’s original web chord builder supplies independent harmony behavior and
reference goldens for the former chord core (deleted in task 2507; the song
player's close-voicing table reproduces only its root-position triads/sevenths).

New does not mean without platform derivation: the app slot's `boot.c`, `calibration.c`,
`device_hal.h`, `host_hal.h` and `update.c` adapt Felucca platform composition
and preserve the relevant notices. The host/WASM shell uses Felucca’s platform
simulation approach. `docs/FELUCCA-README.md` is an unchanged archive of the
upstream README, not ChordBoy-authored prose.

Captures in `design/kid/` are regenerated from this repository’s real firmware
renderer against controlled host fixtures (`tools/kid_screens_tests.sh`); the
contact sheets are layouts of those images.

## Audited ChordBoy-owned carry-over

Source pin: local `~/code/chordboy-fm1`, `task/2436-polish`,
`46023179cb1d8666aa5412c84ec3d1aeb2dbf2ce`. Comparison point for the provenance
review: `aa5875af20e3046ee161f988c5d91d3ae66d0c74`. `git ls-tree`/`cat-file`
proved each candidate absent at that point; history and per-line blame showed
all text lines introduced by subsequent ChordBoy work. Binary art was inspected
visually and by introduction/history. The complete original hashes and full
commits are in [provenance-files.json](provenance-files.json).

| File | Introduced | Post-fork history (newest first) |
| --- | --- | --- |
| `art/prompts/todo-boy-concept.txt` | `6cc253d` | `6cc253d` |
| `art/raw/reduced.txt` | `6cc253d` | `6cc253d` |
| `art/raw/reduction-preview.png` | `6cc253d` | `6cc253d` |
| `art/raw/todo-boy-concept.png` | `6cc253d` | `6cc253d` |
| `assets/chordboy/README.md` | `6cc253d` | `7da8fe8`, `0ced5d6`, `6cc253d` |
| `assets/chordboy/blink.txt` | `6cc253d` | `7da8fe8`, `0ced5d6`, `6cc253d` |
| `assets/chordboy/bob.txt` | `6cc253d` | `7da8fe8`, `0ced5d6`, `6cc253d` |
| `assets/chordboy/font.json` | `6cc253d` | `c9466a0`, `e52cc60`, `6cc253d` |
| `assets/chordboy/idle.txt` | `6cc253d` | `7da8fe8`, `0ced5d6`, `6cc253d` |
| `assets/chordboy/play.txt` | `6cc253d` | `7da8fe8`, `0ced5d6`, `6cc253d` |
| `assets/chordboy/splash-logo.json` | `7da8fe8` | task 2507 (now `KIDBOY`: D B O Y kept, K and I drawn new), `7da8fe8` |
| `assets/chordboy/splash-player.txt` | `7da8fe8` | `7da8fe8` |
| `tools/pixelart.py` | `6cc253d` | `e52cc60`, `7da8fe8`, `6cc253d` |


The PNGs are Todo Boy concept/reduction art, not upstream screenshots. Indexed
maps, font and logo contain ChordBoy-authored pixels. `pixelart.py` validates and
packs them, now generating `firmware/chordboy/art.h`. (The golden generator
`tests/gen_chordboy_goldens.ts`, its output and `tools/chordboy_sheet.py`, also
allowlisted here before, were deleted with the chord app in task 2507.) Do not
expand this per-file allowlist to nearby
legacy tests or implementation files. Current edited versions intentionally
need not match the original-import hashes in the audit JSON.

## Kid Mode assets (tasks 2498 / 2501)

Kid Mode (docs/KID-MODE.md) ships 38 voice clips from Will's "learn with cars" game (`~/code/little-racers/public/audio/`: `A`–`Z`, `0`–`10`, `cheer`). They are ElevenLabs generations (four-voice chorus, Jessica/Laura/Sarah/Liam, `eleven_multilingual_v2`; cheer from `eleven_text_to_sound_v2`) made on Will's account on the **free plan** on 2026-09-30, with provenance in that repository's `ATTRIBUTION.md` and `audio-source/README.md`. Free-plan output is for **non-commercial use with attribution**: these files are not GPL, are for Will's family use, and must keep the credit "elevenlabs.io" wherever they ship (Kidboy shows it on the boot splash: `Felucca 1.6.1 · voices elevenlabs.io`). A commercial or public release needs regenerated speech under a suitable plan. The ka-chow clips (a Disney/Pixar movie quote with no licence) and every other little-racers effect are excluded. Task 2501 retains the MP3s byte-identically in `assets/speech/source/`, with source and converted-clip SHA-256 in `assets/speech/manifest.json` and credit in `ATTRIBUTION.txt`. `gen_speech.py` converts mono 11,025 Hz, trims as specified (preserving the sources’ −20 LUFS level), and uses the unmodified Felucca `sampleio.py` IMA encoder. The external `assets/speech/speech.cbsp` is 94,293 bytes (90,197 B ADPCM; data CRC `c1b23c66`), with 38 `.ima` clips retained beside it. These converted assets retain the same non-commercial/attribution restrictions; see KID-SPEECH.md for reproducibility and verification. Songs are public-domain melodies transcribed into `banks/songs.json` (sources per song in KID-MODE.md); drums are Felucca's synthesized DRUM engine. `tools/kid_speech_measure.py`, `docs/KID-MODE.md` and `docs/kid-mode-mockup.png` (PIL mockup with Inter Tight and the Todo Boy sprite) are ChordBoy-authored.

### Release asset inventory (Kidboy 0.1)

| Asset | Exact inventory / provenance |
| --- | --- |
| Speech source | `assets/speech/source/{A..Z,0..10,cheer}.mp3`, 38 byte-identical ElevenLabs clips; per-file hashes in `assets/speech/manifest.json` |
| Speech conversion | The matching 38 `.ima` files and external `speech.cbsp`, 11,025 Hz IMA ADPCM; bank SHA-256 in the release record, data CRC `c1b23c66`; not embedded in `kidboy.fwsc` |
| Songs | `banks/songs.json`: 27 named kids' song melodies plus ABC and Count to 25; each record has a source, full list in KID-MODE §4; `kid_songs_data.h` generated and drift-checked |
| Drums | Felucca synthesized DRUM KIT, no imported drum recordings |
| Release demo | `tests/kid_release_demo.json` drives the actual firmware DSP/WASM, including the external bank; the 36.9 s WAV and six real LCD captures are attached to task 2508. Voice terms above also apply to the WAV. |

## Whole-tree audit, 2026-10-15

Case-insensitive name/author/identity scans and the old lowercase-prefix scan
were run over the entire working tree, including initialized engines and ignored
build outputs, excluding Git metadata. There are **no application/source/data
hits**. The only remaining two text lines are the explicit identity to recognise
and refuse in IDENTITY.md. Historical restriction wording was rewritten to name
the forbidden lineage generically while keeping the no-import rule intact.
(That audit predates the fork; task 2507 added no legacy material.)

No platform executable file was deleted. The composition excludes Felucca's
sequencer, song, project, user-preset and old panel/editor application sources. The ELF symbol
inventory confirms retained `ENG_DRUM`, `ENG_NOISE`, `ENG_SLICE`, sample tables,
PHYS/Rings and FM6 routines, `AF_M`/`AF_S` safety fonts and `fm1_c1_main` support.
Those credits stay even when an engine is unreachable or core 1 is stopped. Fukiai
icon glyph tables and DotGothic16 are absent from the Kidboy image;
their source-only upstream assets/notices remain for the baseline.

## Files changed from Felucca 1.6.1

Every modified pre-existing file is below. Unlisted base files, including HAL,
loader, startup/linker, engine/DSP, licence texts and baseline golden data, remain
unchanged. The engine submodule pointer is unchanged.

| File | Change |
| --- | --- |
| `BUILDING.md`, `README.md` | Current Kidboy build/test/install entry points. |
| `CREDITS.md`, `LICENSING.md` | Actual Kidboy 0.1 composition, authorship, voice-store terms and retained platform notices. |
| `firmware/src/audio.c` | Optional observer after mixing (speech mix after the master, quiet detection). |
| `firmware/src/ota.c` | Optional app SysEx dispatcher for the bounded backup/speech protocols. |
| `firmware/src/usb.c` | Guarded manufacturer/product strings; upstream defaults unchanged. |
| `tests/fm6bank_test.c` | Preserve scratch-buffer alignment in the host simulator; keep upstream copyright. |
| `tools/build.py` | Kidboy composition/identity, art and song generation checks, MMIO scope and branded outputs. |
| `tools/fm1_install.py` | Lazy Kidboy session backup/restore path; original update flow retained. |
| `tools/gen_aa_font.py` | Face X (120 px, one phase, digits + capitals) for the giant glyphs; existing faces unchanged. |
| `tools/size_fns.py` | App main-loop size marking while protecting ISR-reachable code. |
| `web/emu/build.sh` | Explicit app selection, separate app output and the speech store copy. |

`firmware/src/storage.c` is byte-identical to Felucca again: task 2507 removed
ChordBoy's guarded object-count/sector hook, since Kidboy uses Felucca's own
`OBJ_AUTOSAVE` object.

`git diff --stat a53ecf4 --` applied to the modified pre-existing files:

```text
 BUILDING.md          | 212 +++++++++++++++++----------------------------------
 CREDITS.md           |  70 ++++++++++-------
 LICENSING.md         | 182 +++++++++++++++++--------------------------
 README.md            | 134 ++++++++++++++++----------------
 firmware/src/audio.c |   3 +
 firmware/src/ota.c   |   3 +
 firmware/src/usb.c   |   6 ++
 tests/fm6bank_test.c |  10 ++-
 tools/build.py       |  33 ++++++--
 tools/fm1_install.py |  35 ++++++++-
 tools/gen_aa_font.py |  21 +++--
 tools/size_fns.py    |   7 ++
 web/emu/build.sh     |  28 +++++--
 13 files changed, 370 insertions(+), 374 deletions(-)
```

## Added-file inventory

The complete additions relative to `a53ecf4` are listed here. They are
owned by the ChordBoy/Kidboy contributors except the explicitly identified
Felucca-derived adapters, the upstream README archive, the allowlisted imported
art above, the ElevenLabs voice files and the CC0 sample sources. Generated art,
song headers and captures are included.
`build/` is ignored and contains generated release/test artifacts, not source.
Use `git diff --stat a53ecf4` for the full source-plus-assets change summary.

```text
CLAUDE.md
art/prompts/todo-boy-concept.txt
art/raw/reduced.txt
art/raw/reduction-preview.png
art/raw/todo-boy-concept.png
assets/chordboy/README.md
assets/chordboy/blink.txt
assets/chordboy/bob.txt
assets/chordboy/font.json
assets/chordboy/idle.txt
assets/chordboy/kid-letters.txt
assets/chordboy/kid-numbers.txt
assets/chordboy/kid-piano.txt
assets/chordboy/kid-songs.txt
assets/chordboy/play.txt
assets/chordboy/splash-logo.json
assets/chordboy/splash-player.txt
assets/speech/0.ima
assets/speech/1.ima
assets/speech/10.ima
assets/speech/2.ima
assets/speech/3.ima
assets/speech/4.ima
assets/speech/5.ima
assets/speech/6.ima
assets/speech/7.ima
assets/speech/8.ima
assets/speech/9.ima
assets/speech/A.ima
assets/speech/ATTRIBUTION.txt
assets/speech/B.ima
assets/speech/C.ima
assets/speech/D.ima
assets/speech/E.ima
assets/speech/F.ima
assets/speech/G.ima
assets/speech/H.ima
assets/speech/I.ima
assets/speech/J.ima
assets/speech/K.ima
assets/speech/L.ima
assets/speech/M.ima
assets/speech/N.ima
assets/speech/O.ima
assets/speech/P.ima
assets/speech/Q.ima
assets/speech/R.ima
assets/speech/S.ima
assets/speech/T.ima
assets/speech/U.ima
assets/speech/V.ima
assets/speech/W.ima
assets/speech/X.ima
assets/speech/Y.ima
assets/speech/Z.ima
assets/speech/cheer.ima
assets/speech/manifest.json
assets/speech/source/0.mp3
assets/speech/source/1.mp3
assets/speech/source/10.mp3
assets/speech/source/2.mp3
assets/speech/source/3.mp3
assets/speech/source/4.mp3
assets/speech/source/5.mp3
assets/speech/source/6.mp3
assets/speech/source/7.mp3
assets/speech/source/8.mp3
assets/speech/source/9.mp3
assets/speech/source/A.mp3
assets/speech/source/B.mp3
assets/speech/source/C.mp3
assets/speech/source/D.mp3
assets/speech/source/E.mp3
assets/speech/source/F.mp3
assets/speech/source/G.mp3
assets/speech/source/H.mp3
assets/speech/source/I.mp3
assets/speech/source/J.mp3
assets/speech/source/K.mp3
assets/speech/source/L.mp3
assets/speech/source/M.mp3
assets/speech/source/N.mp3
assets/speech/source/O.mp3
assets/speech/source/P.mp3
assets/speech/source/Q.mp3
assets/speech/source/R.mp3
assets/speech/source/S.mp3
assets/speech/source/T.mp3
assets/speech/source/U.mp3
assets/speech/source/V.mp3
assets/speech/source/W.mp3
assets/speech/source/X.mp3
assets/speech/source/Y.mp3
assets/speech/source/Z.mp3
assets/speech/source/cheer.mp3
assets/speech/speech.cbsp
banks/songs.json
design/kid/card-0.png
design/kid/card-1.png
design/kid/card-2.png
design/kid/card-3.png
design/kid/letter-A.png
design/kid/letter-B.png
design/kid/letter-C.png
design/kid/letter-D.png
design/kid/letter-E.png
design/kid/letter-F.png
design/kid/letter-G.png
design/kid/letter-H.png
design/kid/letter-I.png
design/kid/letter-J.png
design/kid/letter-K.png
design/kid/letter-L.png
design/kid/letter-M.png
design/kid/letter-N.png
design/kid/letter-O.png
design/kid/letter-P.png
design/kid/letter-Q.png
design/kid/letter-R.png
design/kid/letter-S.png
design/kid/letter-T.png
design/kid/letter-U.png
design/kid/letter-V.png
design/kid/letter-W.png
design/kid/letter-X.png
design/kid/letter-Y.png
design/kid/letter-Z.png
design/kid/no-voice.png
design/kid/number-0-full.png
design/kid/number-0.png
design/kid/number-10-full.png
design/kid/number-10.png
design/kid/number-25-full.png
design/kid/number-25.png
design/kid/number-7-full.png
design/kid/number-7.png
design/kid/piano-0.png
design/kid/piano-1.png
design/kid/piano-10.png
design/kid/piano-11.png
design/kid/piano-2.png
design/kid/piano-3.png
design/kid/piano-4.png
design/kid/piano-5.png
design/kid/piano-6.png
design/kid/piano-7.png
design/kid/piano-8.png
design/kid/piano-9.png
design/kid/review-1.png
design/kid/review-2.png
design/kid/review-3.png
design/kid/review-4.png
design/kid/review-5.png
design/kid/sheet.png
design/kid/songs-bob.png
design/kid/songs-idle.png
design/kid/songs-playing.png
design/kid/songs-title-wrap.png
design/kid/speed.png
design/kid/splash.png
docs/ARCHITECTURE.md
docs/BUDGETS.md
docs/FELUCCA-README.md
docs/IDENTITY.md
docs/INSTALL.md
docs/KID-DRUMS.md
docs/KID-MODE.md
docs/KID-SCREENS.md
docs/KID-SONGS.md
docs/KID-SPEECH.md
docs/MANUAL.md
docs/PERSISTENCE.md
docs/PROVENANCE.md
docs/kid-mode-mockup.png
docs/provenance-files.json
firmware/chordboy/app.c
firmware/chordboy/app.h
firmware/chordboy/art.h
firmware/chordboy/backup.c
firmware/chordboy/boot.c
firmware/chordboy/calibration.c
firmware/chordboy/clock.c
firmware/chordboy/device_hal.h
firmware/chordboy/display.c
firmware/chordboy/firmware.c
firmware/chordboy/host_hal.h
firmware/chordboy/identity.h
firmware/chordboy/input.c
firmware/chordboy/input.h
firmware/chordboy/kid.h
firmware/chordboy/kid_drums.c
firmware/chordboy/kid_drums.h
firmware/chordboy/kid_screen.h
firmware/chordboy/kid_songs.c
firmware/chordboy/kid_songs.h
firmware/chordboy/kid_songs_data.h
firmware/chordboy/kid_store.c
firmware/chordboy/kid_store.h
firmware/chordboy/output.c
firmware/chordboy/output.h
firmware/chordboy/platform.h
firmware/chordboy/render.c
firmware/chordboy/render_kid.c
firmware/chordboy/screen.h
firmware/chordboy/sound.c
firmware/chordboy/speech.c
firmware/chordboy/speech.h
firmware/chordboy/speech_upload.c
firmware/chordboy/storage_adapter.c
firmware/chordboy/types.h
firmware/chordboy/update.c
tests/chordboy_identity_test.py
tests/chordboy_input_test.c
tests/kid_app_test.c
tests/kid_drums_test.c
tests/kid_emu_scenario.json
tests/kid_screens_test.c
tests/kid_songs_audio_test.py
tests/kid_songs_generator_test.py
tests/kid_songs_render_test.c
tests/kid_songs_test.c
tests/kid_speech_test.c
tests/kid_speech_upload_test.py
tests/kidboy_backup_test.py
tools/chordboy_capture.mjs
tools/chordboy_host.sh
tools/chordboy_tests.sh
tools/gen_songs.py
tools/gen_speech.py
tools/host_tests.sh
tools/kid_drums_tests.sh
tools/kid_screens_tests.sh
tools/kid_songs_tests.sh
tools/kid_speech_measure.py
tools/kid_speech_tests.sh
tools/kid_speech_upload.py
tools/kidboy_backup.py
tools/pixelart.py
tools/remote_build.sh
web/emu/chordboy.html
web/emu/chordboy_web.c
```
