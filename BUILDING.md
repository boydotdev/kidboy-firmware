# Build Kidboy 0.1

Device compilation runs on the Lenovo (`user@build-host`), never on the
Mini. Use a task worktree and initialize the pinned engine submodule:

```sh
git submodule update --init
./tools/remote_build.sh
```

This produces `build/kidboy.fwsc` (install package, identity `FM-1_938`),
`chordboy.bin` (app; the app slot keeps its inherited name), `chordboy.elf`
(symbols), `loader/ota.bin` and `remote-build.log`. No MIDI backend is opened.
Version/identity come from `firmware/chordboy/identity.h`. Do not use
`--release`; that switch belongs to the retained Felucca baseline.

## Build inputs

- Lenovo Linux x86 JieLi clang 4.0.1 / pi32v2 in `~/.jieli/toolchain`.
- Docker image `fm1-build` with Python, Pillow and fontTools. `remote_build.sh`
  runs `build.sh` under that image with the compiler and SDK mounted read-only.
- The three official AC79NN_SDK_V1.2.1_2023-12-13 inputs in
  `~/.cache/chordboy-firmware-sdk/cpu/wl82/tools/`: `uboot.boot`, `cfg_tool.bin`,
  `cfg/eq_cfg_hw.bin`. Set `CHORDBOY_REMOTE_SDK` to an absolute remote path to
  use another checkout. They are Apache-2.0 and must match the release inputs.
- Felucca-Engines submodule at `c46e0086f69bdc26df1cd144dca9e683cc4531dd`.
- The tracked CC0 sample assets, Todo Boy art (`assets/chordboy/`) and `banks/songs.json`.
  The kid voices (`assets/speech/speech.cbsp`) are not in the image; they are uploaded
  separately (docs/INSTALL.md).

The runner supports `CHORDBOY_BUILD_HOST`, `CHORDBOY_BUILD_DIR` (inside remote
`~/.cache/chordboy-firmware-builds/`), `CHORDBOY_REMOTE_TOOLCHAIN`,
`CHORDBOY_REMOTE_SDK`, `CHORDBOY_BUILD_IMAGE` and inherited `FELUCCA_*` knobs.
Defaults define the release; custom flags produce another artifact.

## Full host suite

```sh
./tools/remote_build.sh --app felucca
AC79_SDK="$HOME/.cache/chordboy-firmware-sdk" ./tools/host_tests.sh
./tools/remote_build.sh
sh tools/chordboy_tests.sh
```

The first build supplies inherited golden/target-cost artifacts. The host runner
includes the Kidboy suite (`tools/chordboy_tests.sh`: app, songs, drums, speech,
screens, fake-device installer/backup tests and the WASM scenario when
Emscripten/Node are available), the original platform tests, engine goldens and
web tests. It uses `/usr/bin/cc`.
On macOS 27, UBSan replaces the broken local ASan runtime. Linux ASan+UBSan
supplements memory-safety coverage. Do not rewrite golden/CPU budgets merely to
pass. Set `DAISYSP=/path/to/DaisySP` for the optional PHYS float-reference check.

Use Python with Pillow for capture tools, Node.js and Emscripten for WASM.

## Clean source archive reproduction

A Git archive excludes build artifacts and does not populate submodules. From
a clean committed worktree, choose a new directory (do not reuse an old build):

```sh
release_source=$(mktemp -d /tmp/kidboy-0.1-source.XXXXXX)
git archive HEAD | tar -x -C "$release_source"
git -C firmware/engines archive HEAD | tar -x -C "$release_source/firmware/engines"
(cd "$release_source" && ./tools/remote_build.sh)
cmp build/kidboy.fwsc "$release_source/build/kidboy.fwsc"
cmp build/chordboy.bin "$release_source/build/chordboy.bin"
cmp build/loader/ota.bin "$release_source/build/loader/ota.bin"
```

Each basename gets a separate remote source cache, so the clean archive build
cannot inherit generated output from the worktree build. Keep the corresponding
source archive and licence texts with release distributions. Actual measured
budgets are in `docs/BUDGETS.md`.

For installation, use [docs/INSTALL.md](docs/INSTALL.md). Build and test commands
above never contact a device. There is no Kidboy web installer.
