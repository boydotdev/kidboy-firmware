# Kid Mode screens (task 2502)

> **Since task 2507**: the exit overlay, the `Kid Mode` label, the grown-up
> hint and the Color Splash atmosphere are gone (no exit gesture, plain
> backgrounds; `exit_tenths` left the snapshot). `render.c` now holds only the
> shared text/sprite helpers, the KIDBOY boot splash and the strip engine; a
> plain SONGS screen sends 20 strip DMAs per 3 s (mascot strips on beats only).
> `tools/kid_screens_tests.sh` regenerates `design/kid/` including `splash.png`
> and `no-voice.png`. Measurements below are the history of task 2502.

The renderer consumes only `cb_screen_t` and its verbatim `cb_kid_screen_t`
snapshot contract. Task 2503 supplies that snapshot and selects `CB_VIEW_KID`;
this task does not change app controls, player, sound, speech or persistence.
The normal renderer path is unchanged apart from a kid-view branch and the
larger snapshot cache.

`render_kid.c` draws four card splashes, SONGS idle/playing, LETTERS, NUMBERS,
PIANO, a speed toast and the exit overlay. Every view keeps the sound name,
card pips, Kid Mode label and grown-up gesture hint. Song titles wrap at a
space, and a miniature piano lights sounding pitches (notes beyond F3–G5 are
octave folded into the strip). `owned_pitch_bits` also supplies Color Splash;
the adult preview chord is ignored in Kid Mode.

Mascot bob/blink selection comes from `kid.beat & 1`. Integration can supply a
brief odd beat for idle blinks; the renderer never polls the player. Exit and
speed timing likewise come from snapshot fields. All views use the existing
strip canvas; there is no framebuffer, heap, pool allocation or new DMA path.
The shared alpha decoder uses a local RGB565 ramp so Felucca's monochrome theme
cannot turn pitch colours grey or black.

## Assets and typography

Inter Tight 700 at **120 px**, one phase, capital height 88 px. X contains
`0-9 A-Z`; its generated tables cost **19,437 B on macOS / 19,814 B on the
Lenovo** (including Huffman, glyphs, kerning and extras; the device font
structure is another 36 B). The generator asserts the 20,035 B table allowance.
FreeType rasterizer versions account for the platform difference. X is emitted
to the included `build/gen/ui_fonts_kid.h`; the existing S/M/L spacing harness
continues to inspect its own faces, while kid tests cover X glyphs and bounds. The existing
OFL notice and `assets/fonts/OFL.txt` are retained.

The sharp is the existing audited pixel glyph at 10× beside the XL letter.
Card names/countdown digits use the pixel face at 3× (21 px capitals). These
budget choices are recorded in KID-MODE §7: using face L for two labels pulled
about 7 KB of otherwise unlinked font data into the device image. L still gains
Z for full coverage. M/S labels use Inter Tight at the specified sizes.

Four original hand-drawn indexed 40×40 card maps follow the existing Todo Boy
palette/style. `pixelart.py build --check` validates connectivity, palette,
dimensions and generated-header equality. Cost: **3,200 B pixels + 128 B
palettes = 3,328 B**, below the 3,500 B allowance.

## Device measurement

`tools/remote_build.sh` on the Lenovo, same default configuration as clean main
`3f7faa9`; no temporary firmware wiring was needed for the render case.

| Resource | Baseline | Kid screens | Delta | Spare |
| --- | ---: | ---: | ---: | ---: |
| App | 359,888 | 385,316 | +25,428 | 196,248 |
| RAM .data + .bss | 61,444 | 61,572 | +128 | 12,156 |
| Pool | 311,224 | 311,224 | 0 | 57,416 |

The app delta fits the 28,535 B screens allocation (20,035 font + 3,500 icons
+ 5,000 views). After X tables and icons, 2,286 B remain for the font structure,
renderer code/labels/alignment. The kid snapshot is 60 B; the two existing
snapshot copies explain most of the RAM change. RAM-call, MMIO, image,
startup/alignment and headroom gates pass. No device was contacted.

## Verification and integration handoff

- `tools/kid_screens_tests.sh`: UBSan fixture rendering and PNG/contact sheets
  under `design/kid/`. Covers all four cards, all letters, 0/7/10/25 with partial
  and complete counts, twelve note names, idle/bob, long wrapped title,
  atmosphere on/off, three exit holds and speed toast.
- Fresh and incremental pixels match. A glyph change uses at most eight DMA
  strips; unchanged snapshots use none. Every letter has over 100 pixels of
  its exact pitch colour, including the cyan/green/blue cases that a monochrome
  ramp would lose. X/L/M glyph coverage is checked.
- SONG: 20 strip DMAs/3 seconds without atmosphere, 68 with atmosphere, using
  600 ms beat changes. Bob touches four strips. At most one additional drift
  strip per 15 ms tick; a progressing song with bob and atmosphere uses at most
  six total strips (four mascot + one progress + one drift), never eight.
- (until task 2507) `tools/render_chordboy.sh` ran both adult and kid draw suites and generated
  their review sheets; it was deleted with the adult views.

Task 2503 should fill `kid`, clear irrelevant adult overlays/messages on entry,
set `owned_pitch_bits` and `active` for sounding notes, and advance `beat` for
song beats/idle blinks. The renderer consumes `speed_toast` and `exit_tenths`
as already-timed fields. It does not enforce or advance their lifetimes.

Final checks: `AC79_SDK=$HOME/.cache/chordboy-firmware-sdk tools/host_tests.sh`
exited 0 with **ALL HOST TESTS PASSED**, including `tools/chordboy_tests.sh`,
both renderer suites, S/M/L spacing, unchanged DSP goldens, fuzz, target cost,
and native/WASM sample equality. macOS uses the repository's UBSan compatibility
mode. Five review sheets were posted with `say-image`, each 39–64 KB; native
individual PNGs and the full sheet are committed under `design/kid/`.
