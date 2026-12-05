# Kidboy budgets

Measured with `tools/remote_build.sh` on the Lenovo (`user@build-host`,
Docker `fm1-build`, JieLi clang 4.0.1 / pi32v2, AC79NN_SDK_V1.2.1 inputs in
`~/.cache/chordboy-firmware-sdk`), default device features (FELUCCA_FLASH, OTA,
UAC, UART and CPU2 support on; CDC off). `tools/build.py` fails the build if any
gate below is missed.

## Kidboy 0.1 release candidate — task 2508 (2026-10-18 UTC)

Fresh `tools/remote_build.sh` from landed **main `38d84423c577cc355690bad37dc48394dc72c6c9`**
(the task worktree at exactly that main tree), same toolchain/default features
as above. All gates **PASS**, exit 0. No FM-1 access. Later release-record
commits change docs only. Package SHA-256:
`2173dca84ea5d5808cc39ce058f8af57a461f8f6b0f6b8d14c88b38966c90405`.

| Resource | Used | Capacity | Spare | Result |
| --- | ---: | ---: | ---: | --- |
| App image | **350,008 B** | 581,564 B | 231,556 B | PASS, inside app slot |
| RAM budget (.data + alignment + .bss) | **43,108 B** | 73,728 B | 30,620 B | PASS, ≥4,096 B spare |
| Pool | **301,984 B** | 368,640 B | 66,656 B | PASS, ≥8,192 B spare |
| `.noinit` | **204 B** | 15,696 B (`0x3D50`) | 15,492 B | PASS, linker region fits |
| Package `kidboy.fwsc` | **610,090 B** | package container | — | PASS, identity `FM-1_938` |
| `.ram_text` | 916 instructions | — | — | PASS, no calls |
| `.c1_text` | 50 instructions | — | — | PASS, only its job called |
| MMIO / ROM / startup / alignment audits | — | — | — | PASS, MMIO in HAL only |

ELF section headers (`build/chordboy.elf`): `.data` 396 B at `0x01C08000`,
52 B alignment gap, `.bss` 42,660 B at `0x01C081C0`; `_bss_end` therefore
charges 43,108 B to RAM. `.pool` 301,984 B at `0x01C1A000`; `.noinit` 204 B
at `0x01C7C000` (outside RAM/pool, measured separately, not hidden in either).
The `.noinit` check is link-region fit; it has no separate spare-byte policy.

`sh tools/chordboy_tests.sh` and the full
`AC79_SDK=$HOME/.cache/chordboy-firmware-sdk tools/host_tests.sh` both exit 0;
the latter prints **ALL HOST TESTS PASSED**. Native toddler play adds 2,400
dense panel bursts, held-key card changes, sound/speed/drums under a song,
fresh-vs-incremental LCD pixels and saved-record reboot. WASM adds 480 bursts
with all pitch claims clear after stop. DSP goldens unchanged; target CPU,
RAM-call and MMIO gates green. macOS 27 uses the documented UBSan compatibility
mode; optional DaisySP reference skipped. Hardware timing and speaker balance
remain for install acceptance.

Pinned package, speech bank, source archive and logs:
`~/fm1-backups/kidboy-0.1-38d8442/`.
See [the release record](releases/kidboy-0.1.md) for hashes and device acceptance.

## Kidboy 0.1 (task 2507)

| Resource | Used | Capacity | Spare | Gate |
| --- | ---: | ---: | ---: | --- |
| App image | **350,008** | 581,564 (app slot) | 231,556 | must fit the slot |
| RAM .data+.bss | **43,108** | 73,728 | 30,620 | ≥ 4,096 spare |
| Pool | **301,984** | 368,640 | 66,656 | ≥ 8,192 spare |
| Package `kidboy.fwsc` | 610,090 | fixed | — | identity `FM-1_938` |
| `.ram_text` (flash driver in RAM) | 916 instructions | — | — | no calls |
| `.c1_text` (core-1 wait loop) | 50 instructions | — | — | only its job called |
| Register access | — | — | — | `hal/` only (src/, engines/src/, loader/ clean) |

Package SHA-256 at the landed commit: `2173dca84ea5d5808cc39ce058f8af57a461f8f6b0f6b8d14c88b38966c90405` (built from `da370ee`; later commits change docs only).

### Against ChordBoy

| Build | App image | RAM | Pool |
| --- | ---: | ---: | ---: |
| ChordBoy main `ce2e5f5` (fork lineage, Color Splash) | 359,888 | 61,444 | 311,224 |
| Kidboy 0.1 | 350,008 | 43,108 | 301,984 |
| Task 2540 (11 songs changed, ABC fix, per-card kits, 7 more sounds) | 350,516 | 43,108 | 301,984 |
| Task 2540 + built-in speech 11–25 (51,480 B ADPCM) and COUNT TO 25 | 402,320 | 43,108 | 301,984 |
| Task 2540 + Life Is a Highway, Monsters, Inc., K1-paced dot count | 402,536 | 43,108 | 301,984 |
| Felucca 1.6.1 baseline (`--app felucca`, same tree) | 511,644 | 60,984 | 328,896 |

Kidboy is about 10 KB smaller than ChordBoy, not the "much smaller" first
expected: the ChordBoy application code was never the bulk of the image.
Named symbols in the ELF (`nm -S`, flash sections, 346,442 B total) split as:

| Part | Bytes |
| --- | ---: |
| Felucca platform: DSP engines and presets, voices, FX, USB/UAC, storage, OTA, startup | 133,740 |
| CC0 sample data `SMP_DATA` (PIANO, FLUTE, SAX need SAMPLE; SLICE's data rides along) | 126,744 |
| UI faces S/M/L (Inter Tight; the kid screens and safety screens) | 35,990 |
| Kid app and its data (`cb_*`/`CB_*`: songs 4,058, icons 3,328, art, glyphs, app, speech, renderer) | 30,118 |
| Face X (120 px giant letters/numbers) | 19,850 |

Deleting the ChordBoy app (chord core, motion, sequencer, banks with ten factory
banks, FX/patch pages and user patches, Options, routing, adult views and Color
Splash) removed roughly the same number of bytes the Kid modules and face X
added. A materially smaller image would mean removing Felucca engines and
samples the SELECT table never reaches (SLICE, GRAIN, PHASE, TRIO, NOISE …),
which is a Felucca-platform edit (engine table) this task did not make; there is
no pressure to, with 231 KB of slot spare.

RAM fell by 18 KB (ChordBoy's 27 × 3 motion voices, banks/undo, sequences,
settings/restore copies and the 3 KB patch transfer buffer are gone). Host-side
sizes (`tests/kid_app_test.c`): app state 152 B, song player 96 B, screen
snapshot 60 B.

### CPU

Drums share Felucca's 8-voice budget. Host instructions per sample
(`tools/kid_drums_tests.sh`, tests/regress method): PIANO melody + 3 harmony +
4 drums ≈ 971, against the worst single-part case PHASE/WIRE ≈ 1,746 (≈ 56 %).
Speech adds one ADPCM nibble per four output samples after the master. The
inherited Felucca regress suite reports 0 CPU entries over budget. On-device
load and stack high-water are not instrumented (no device contact).

## How to reproduce

```sh
./tools/remote_build.sh --app felucca          # baseline artifacts for the inherited suite
AC79_SDK="$HOME/.cache/chordboy-firmware-sdk" ./tools/host_tests.sh   # → ALL HOST TESTS PASSED
./tools/remote_build.sh                        # the Kidboy package and the table above
sh tools/chordboy_tests.sh                     # Kidboy suites + WASM scenario
```

macOS 27 replaces ASan with UBSan in the host runner (its ASan runtime hangs);
the Kid suites run under UBSan with `halt_on_error`. The optional DaisySP PHYS
reference comparison is skipped unless `DAISYSP` is set.

ChordBoy's own budget history (tasks 2443–2502) stays in chordboy-firmware's
`docs/BUDGETS.md`; this file starts at the split.
