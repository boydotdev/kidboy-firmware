# Installing Kidboy (and switching back to ChordBoy)

**Only an install task, after Will's explicit OK, follows this runbook.** No
implementation task contacts, enumerates, probes or flashes the FM-1.

The FM-1 holds one firmware at a time. Kidboy and ChordBoy are both Felucca 1.6.1
applications with the same identity `FM-1_938` and the same Felucca update
loader (`FELUCCA-LOADER-1`), so switching in either direction is an ordinary
own-loader update: no V15 bridge, no erase, no `--force`. The loader rewrites
and verifies only the app interval `[0x4000, 0x93000)`; storage outside it is
left alone (flash map in [PERSISTENCE.md](PERSISTENCE.md)). Both packages stay
in `~/fm1-backups/` so Will can switch whenever he likes.

For the pinned Kidboy 0.1 package, source and bank hashes, follow the
[release acceptance checklist](releases/kidboy-0.1.md#install-acceptance-checklist-authorized-install-task-only).

## Before the first install (ChordBoy running)

1. In a **chordboy-firmware** worktree, make a fresh ChordBoy backup with *its*
   tool (`tools/fm1_install.py --backup FILE`). Kidboy never touches those
   objects, but the backup is the rollback evidence. Keep the ChordBoy package
   it is running (from `~/fm1-backups/`) next to it.
2. Build Kidboy (`tools/remote_build.sh`), then copy `build/kidboy.fwsc` to
   `~/fm1-backups/kidboy-<main SHA>.fwsc` and record its SHA-256. Verify the
   marker offline: `python3 -c "import sys; sys.path.insert(0,'tools'); import fm1_install as f; print(f.product_of(open('build/kidboy.fwsc','rb').read()))"`
   prints `FM-1_938`.
3. A venv with `mido` and `python-rtmidi`; a direct USB data cable; the Mac awake.

## Install Kidboy

From a kidboy-firmware worktree at the packaged commit:

```sh
python3 tools/fm1_install.py ~/fm1-backups/kidboy-<sha>.fwsc
```

The CLI hands the package to the running firmware's M-UPGRADE entry (stage
one stages the loader at 0xE0000), the loader writes and verifies the app
(stage two) and the device restarts. It must come back as `FM-1_938`; because
ChordBoy reports the same identity, also confirm the boot splash reads
**KIDBOY 0.1** and the USB port name is **KIDBOY FM-1**. If USB drops during
stage two, the next boot returns to update mode: run the same command with the
same package to finish. Never probe in a loop.

## Upload the voices (once)

The spoken letters and numbers are an external store at 0xC2000 (outside the
app, so it survives later firmware updates). With nothing held and no song
playing:

```sh
python3 tools/kid_speech_upload.py assets/speech/speech.cbsp --check   # offline
python3 tools/kid_speech_upload.py assets/speech/speech.cbsp
python3 tools/kid_speech_upload.py --info
```

`--info` must report valid, 38 clips, 11,025 Hz and the data CRC of
`assets/speech/speech.cbsp` ([KID-SPEECH.md](KID-SPEECH.md)). Until then the
toy shows *NO VOICE* once at start-up and runs silently without speech.

## Acceptance on the device

Follow the checklist in [KID-MODE.md §10](KID-MODE.md#device-acceptance-checklist-install-task):
every card and key, all 12 drums, OCT stops, both-OCT held 10 s (stop only, no
UBOOT), a power cycle restores card/sound/speed, voices intelligible, and no
dropouts under stress. Record the package SHA-256 and the store CRC in the
install task's thread. A Kidboy session backup:
`python3 tools/fm1_install.py --backup ~/fm1-backups/kidboy-session.json`.

## Back to ChordBoy

From the chordboy-firmware worktree, install its package with its own CLI:

```sh
python3 tools/fm1_install.py ~/fm1-backups/<chordboy package>.fwsc
```

ChordBoy finds its keys, banks, sequences, routing and user sounds exactly as it
left them; Kidboy's KBS1 record and the voice store simply sit unused (and are
found again the next time Kidboy is installed). Calibration is shared.

## Recovery

A broken install is recovered the Felucca way: the update loader resumes an
interrupted stage two; the USB soft key (`usb.uboot_req`) and the boot guard
(two failed boots) still enter UBOOT. No button gesture does — that was removed
on purpose for a toddler. A broken SPL needs the hardware recovery tooling
referenced in Felucca's BUILDING.md. No boot stub or SAFE MODE is added.
