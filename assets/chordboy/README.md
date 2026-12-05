# Todo Boy art sources

Kidboy's audited 38×63 Pocket Prodigy frames (`idle`, `blink`, `play`, `bob`,
originally drawn for ChordBoy), the 47×63 Lap Session splash player, the 6×8
`KIDBOY` splash logotype (`splash-logo.json`), the 5×7 pixel font and the four
40×40 kid card icons (`kid-songs`, `kid-letters`, `kid-numbers`, `kid-piano`).
`.` is transparent; `1`..`f` use each map's explicit fifteen-colour palette.
Keep integer scaling, binary alpha and connected silhouettes. (The directory
keeps its inherited name, like `firmware/chordboy/`.)

`python3 tools/pixelart.py build` validates the maps and generates
`firmware/chordboy/art.h`. `build --check` verifies exact reproducibility and is
a device-build gate. The flash data is 4-bpp, with zero as transparent; the
renderer emits colour runs into Felucca's existing DMA canvas without
allocating a framebuffer, decode buffer or heap storage.

`tools/kid_screens_tests.sh` compiles the actual Kidboy host composition, runs
the draw assertions and writes every reviewed screen and the contact sheets to
`design/kid/`. No legacy application renderer/tests/emulator were carried over.

`art/raw/` and `art/prompts/` retain our earlier concept/reduction history;
those files are not current sprite sources or firmware dependencies.
Provenance and original file hashes: [PROVENANCE.md](../../docs/PROVENANCE.md).
Copyright (C) 2026 ChordBoy contributors, GPL-3.0-only.
