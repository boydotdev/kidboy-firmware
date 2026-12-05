# Kidboy Firmware for the FM-1

A toddler-friendly musical toy firmware for the M-VAVE FM-1: every press makes a sound, no menus or settings to get lost in, and four cards on the PRESETS wheel:

- **SONGS** — each of the 27 keys plays a public-domain nursery song.
- **LETTERS** — shows a giant letter A–Z, speaks it, and plays a note (rightmost key sings the ABC song).
- **NUMBERS** — displays a number, counts dots up to it, and speaks the number (rightmost key counts to ten).
- **PIANO** — keys play their real pitches and show the note name.

The twelve buttons trigger per-card drum kits, `SELECT` chooses among seventeen sounds, `MASTER` adjusts volume, and `OCT−` / `OCT+` stop all sound. The firmware remembers the last card, sound, and song speed.

Kidboy is a standalone firmware forked from `chordboy-firmware` and built on [Felucca 1.6.1](https://github.com/hugelton/Felucca/tree/a53ecf4) by Leo Kuroshita / Hügelton Instruments, using the [Felucca-Engines](https://github.com/hugelton/Felucca-Engines) MIT submodule (`firmware/engines`). Flashing Kidboy leaves ChordBoy's saved keys untouched in flash ([PERSISTENCE.md](docs/PERSISTENCE.md)).

## Submodules

Initialize the `Felucca-Engines` submodule before building or running host tests:

```sh
git submodule update --init
```

## Build

Device compilation requires the Linux x86_64 JieLi `pi32v2` toolchain, the official AC79 SDK inputs, and Docker image `fm1-build` (see [BUILDING.md](BUILDING.md) for prerequisites):

```sh
CHORDBOY_BUILD_HOST=user@build-host ./tools/remote_build.sh
```

`remote_build.sh` copies the tree to an isolated cache on `CHORDBOY_BUILD_HOST`, builds inside `fm1-build`, runs Felucca size/RAM/MMIO gates, and downloads `build/` (`kidboy.fwsc`, `chordboy.bin/.elf/.dis`, and `loader/ota.bin`).

## Test and Simulate

```sh
AC79_SDK="$HOME/.cache/chordboy-firmware-sdk" ./tools/host_tests.sh
sh tools/chordboy_tests.sh              # Kidboy checks alone (no device build needed)
tools/chordboy_host.sh out.png          # Render the real firmware screen natively
sh web/emu/build.sh --app chordboy && node tools/chordboy_capture.mjs out.png tests/kid_emu_scenario.json
python3 -m http.server 8790 --directory build/chordboy-emu
```

Open `http://localhost:8790/` for the WebAssembly emulator. See [docs/MANUAL.md](docs/MANUAL.md), [docs/KID-MODE.md](docs/KID-MODE.md), [docs/INSTALL.md](docs/INSTALL.md), and [docs/BUDGETS.md](docs/BUDGETS.md).

## License & Attribution

GPL-3.0-only as a whole — see [LICENSE](LICENSE), [LICENSING.md](LICENSING.md), [CREDITS.md](CREDITS.md), and [LICENSES/](LICENSES/). Built on [Felucca](https://github.com/hugelton/Felucca) (GPL-3.0) and [Felucca-Engines](https://github.com/hugelton/Felucca-Engines) (MIT). Voice attribution is documented in [docs/PROVENANCE.md](docs/PROVENANCE.md). Kidboy is independent of M-VAVE and Hügelton Instruments.
