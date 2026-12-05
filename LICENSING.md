# Kidboy 0.1 licensing

The firmware as a whole is **GPL-3.0-only**. The unmodified GNU GPL version 3
text is in [LICENSE](LICENSE). This file records the Kidboy 0.1 build composition;
it does not change any original file’s licence or copyright notice.

Copyright (C) 2026 ChordBoy contributors (Will and collaborators), who also
write Kidboy; per-file headers keep that name.
Felucca platform: Copyright (C) 2026 Leo Kuroshita (@kurogedelic),
Hügelton Instruments. Base: Felucca 1.6.1, `a53ecf4`.

## In the device image / install package

| Component | Attribution and licence | Source / notice |
| --- | --- | --- |
| Kid app (cards, songs and player, drums, speech decoder/uploader, kid screens, session/backup), pixel renderer, Todo Boy art and pixel glyphs | ChordBoy/Kidboy contributors, GPL-3.0-only | `firmware/chordboy/`, `assets/chordboy/`, `art/`, `banks/songs.json`, `LICENSE` |
| Hardware support, startup, audio/voices/FX, storage, USB/MIDI, update loader and build/installer tools | Leo Kuroshita / Hügelton Instruments, GPL-3.0-only | Felucca 1.6.1 files and their retained headers; `LICENSE` |
| PHASE waveforms from CrispyZebra; DRUM voices and Hügelton Sample Pack | Leo Kuroshita / Hügelton Instruments, GPL-3.0 (sample pack GPL-3.0-only) | `firmware/src/eng_phase.c`, `eng_drum.c`, `drum_voice.c`, `tools/gen_waves.py` |
| ANALOG, LOFI, TRIO, WHEEL, NOISE and shared DSP | Hügelton Instruments, MIT | `firmware/engines/` at `c46e0086f69bdc26df1cd144dca9e683cc4531dd`; `LICENSES/MIT-Felucca-Engines.txt` |
| PHYS fixed-point modal/string/resonator models from DaisySP | Electrosmith, Corp and Emilie Gillet, MIT | `firmware/src/phys_dsp.c`, `LICENSES/MIT-DaisySP.txt` |
| PHYS sympathetic strings from Rings | Emilie Gillet, MIT | `firmware/src/phys_symp.c`, `LICENSES/MIT-Rings.txt` |
| FM6 synthesis from msfa (Dexed) | Google Inc. and Pascal Gauthier, Apache-2.0 | `firmware/src/fm6_core.c`, `LICENSES/Apache-2.0-msfa.txt`; only msfa is used, factory patches are Felucca’s |
| SAMPLE instrument data, also referenced by retained SLICE DSP | Versilian Studios VSCO-2 Community Edition and VCSL, CC0 1.0 | `assets/samples-cc0/ATTRIBUTION.txt` and `CREDITS.txt` (CC0 source links) |
| Inter Tight raster text for the kid screens (faces S/M and the 120 px face X) and calibration/fault/update screens | The Inter Project Authors, SIL OFL 1.1 | `assets/fonts/InterTight[wght].ttf`, `LICENSES/OFL-InterTight.txt` |
| Second-core startup, mailbox/guards and FX split support | X0X / charlesvestal; dual-core findings by Melodee / keremimo; split, measurements and hardening after Jangada / zednaked; GPL-3.0 | `firmware/hal/fm1_cpu1.{h,S}`, `firmware/src/fx.c`; notices retained. Linked, but Kidboy does not start the second core. |
| Package SPL, chip configuration and hardware EQ | JieLi Technology, Apache-2.0 | AC79NN_SDK_V1.2.1_2023-12-13: `uboot.boot`, `cfg_tool.bin`, `cfg/eq_cfg_hw.bin`; `LICENSES/Apache-2.0.txt` |

The VOICE engine uses klattsch by Tony Gies (MIT) as a design reference, with
formant data from Klatt (1980) and Hillenbrand et al. (1995); no klattsch code
was copied. Its attribution remains in [CREDITS.md](CREDITS.md).

## Outside the image: the kid voice store

`assets/speech/` (source MP3s, converted clips and `speech.cbsp`) is uploaded to
the FM-1's flash separately and is **not** GPL: ElevenLabs free-plan output,
non-commercial use with attribution, for Will's family. The boot splash carries
the "voices elevenlabs.io" credit. A public or commercial release needs
regenerated speech under a suitable plan (PROVENANCE.md, KID-SPEECH.md).
The bank contains A–Z, 0–10 and cheer, 38 clips; 11–25 (same voices and terms) are compiled into the app from `firmware/chordboy/kid_speech_numbers.h`. Demo audio containing these
voices has the same terms; retain `assets/speech/ATTRIBUTION.txt` with copies.
The song melodies (mostly public domain; a few modern kids' songs since task 2540, private family build) plus ABC and Count to 25; their
transcriptions, player and generated song tables are contributor GPL-3.0-only
work (`banks/songs.json`, `firmware/chordboy/kid_songs_data.h`).

Only the SELECT table's engines are reachable (SAMPLE, FM6, WHEEL, LOFI, VOICE,
PHYS, ANALOG) plus DRUM on part 1, but Felucca's shared engine table links every
engine's DSP and data (including NOISE, SLICE and their samples), so all their
notices remain. The ELF/disassembly audit is recorded in PROVENANCE.md.

The SDK inputs are unmodified external build inputs, not vendor FM-1 firmware.
The SDK has no NOTICE file in the inspected release. Package distributions carry
its Apache licence. No official M-VAVE firmware is bundled; the V15 bridge must
be supplied separately and verified by its exact hash.

## Host tools, emulator and retained upstream source

New tools/tests, docs and the generated pixel font are GPL-3.0-only. The Kidboy
emulator uses Felucca’s host/HAL approach, whose browser design credits X0X
(charlesvestal, GPL-3.0). It uses system fonts, not DotGothic16.

Upstream baseline files are kept for regression and provenance. Their unmodified
notices and `LICENSES/` remain with source: Fukiai (MIT) and DotGothic16 (OFL)
belong to the retained upstream UI/site, not the shipped Kidboy runtime UI.
Their raster/font data are absent from the Kidboy image. Upstream
sequencer/editor/site features are not Kidboy features.
Build dependencies such as Pillow, fontTools, Markdown, Emscripten and the
compiler do not become bundled application code merely by generating files.

## Distribution

Keep `LICENSE`, `LICENSING.md`, `CREDITS.md`, `LICENSES/` and the sample attribution
with the package. Supply the corresponding source, including the pinned engine
submodule, scripts, assets and build instructions. A top-level `git archive`
alone omits the submodule: include its separate archive under `firmware/engines/`.
The release source archive does this. Do not remove or rewrite original
SPDX/copyright headers. See [docs/PROVENANCE.md](docs/PROVENANCE.md) for ownership
and exact platform changes.

Kidboy is independent of M-VAVE, Hügelton Instruments and ElevenLabs. Those
product and company names remain their owners’ names. The firmware enables no radio.
