# Kidboy 0.1 release candidate

Prepared 2026-10-17 PDT (2026-10-18 UTC), task 2508. This is the separate,
always-Kid firmware for the FM-1; installing it replaces ChordBoy on the unit.
Simulator and build acceptance passed. No FM-1 was contacted, enumerated,
probed or installed in this task. Device acceptance below is still pending
Will's authorization in the install task.

## Pinned inputs and files

- Firmware source: `38d84423c577cc355690bad37dc48394dc72c6c9` on Kidboy main. Subsequent release-record and
  budget commits change documentation only; the packaged firmware sources are
  identical. Platform: Felucca 1.6.1 `a53ecf4`; engine submodule:
  `c46e0086f69bdc26df1cd144dca9e683cc4531dd`.
- Built with `tools/remote_build.sh` from that landed main tree, in the task
  worktree; Lenovo `user@build-host`, Docker `fm1-build`, JieLi clang 4.0.1,
  AC79NN_SDK_V1.2.1, default device features. No hardware backend is opened.
- Package: `~/fm1-backups/kidboy-0.1-38d8442/kidboy.fwsc`, 610,090 B.
  SHA-256: `2173dca84ea5d5808cc39ce058f8af57a461f8f6b0f6b8d14c88b38966c90405`.
  Build identity `FM-1_938`, splash **KIDBOY 0.1**, USB **KIDBOY FM-1**.
- External speech bank: `~/fm1-backups/kidboy-0.1-38d8442/speech.cbsp`, 94,293 B.
  SHA-256: `09a67a676ca834907f31b0244053a5cf3b2f7302c0add270bbd694f47055e3d1`.
  CBSP v1, 38 clips, 11,025 Hz, 90,197 B data, data CRC-32 `c1b23c66`.
  **The package does not contain the bank. Upload it separately.**
- Corresponding source, including the pinned engine submodule:
  `~/fm1-backups/kidboy-0.1-38d8442/source.tar.gz`.
  The release directory also retains licence texts, credits, sample and voice
  attribution, and the build/test logs. Voice assets and the demo WAV are
  ElevenLabs free-plan output for non-commercial family use with attribution;
  firmware is GPL-3.0-only. See [LICENSING.md](../../LICENSING.md).

## Completed acceptance in simulation

- `sh tools/chordboy_tests.sh`: PASS, real DSP/native app, songs, drums,
  speech decoder/upload with fake flash, pixel renderer, identity and backup
  fake-backend checks, WASM walkthrough and toddler replay.
- `AC79_SDK=$HOME/.cache/chordboy-firmware-sdk tools/host_tests.sh`: PASS,
  **ALL HOST TESTS PASSED**, including unchanged DSP goldens, fuzz, target
  budgets and native/WASM audio equality. macOS 27 uses the runner's UBSan
  compatibility mode in place of ASan; optional DaisySP reference skipped.
- Native toddler play: 2,400 dense input bursts, simultaneous held keys,
  buttons and wheel changes, sound/speed changes under a song, switching cards
  mid-song/with held keys, stop recovery, quiet save and reboot from the
  captured KBS1 record. Incremental LCD pixels match a forced fresh draw.
- WASM toddler replay: 480 dense bursts across cards with sound/speed changes,
  then stop; all 128 pitch ownership probes clear after each recovery, with
  no speech or drums left active. No hang, stuck note, crash or pixel mismatch
  was found, so no runtime repair was needed.
- Demo: `tests/kid_release_demo.json` → 36.91 s stereo 44.1 kHz 16-bit WAV,
  real firmware DSP with speech. Card picker → Twinkle → drums → A B C →
  1 2 3 → piano plinks/chord. Peak 17,764/32,767, zero hard-clipped samples.
  WAV and six real 240×240 LCD screenshots delivered in task 2508.
- Exact image/RAM/pool/noinit figures and every device gate:
  [BUDGETS.md](../BUDGETS.md), top entry. No on-device timing or speaker test
  is inferred from the simulator.

Reproduce the release demo without touching hardware:

```sh
sh web/emu/build.sh --app chordboy
node tools/chordboy_capture.mjs build/kid/release-demo/final.png tests/kid_release_demo.json
```

## Install acceptance checklist (authorized install task only)

Use [INSTALL.md](../INSTALL.md) for the full runbook. Record actual results in
the install thread; unchecked items here remain pending.

- [ ] Obtain Will's explicit install OK. While ChordBoy is still running, use
  its own tools to make a fresh full backup. Retain its current `.fwsc` in
  `~/fm1-backups/`; record its absolute path and SHA-256 for rollback.
- [ ] Verify the Kidboy package and bank SHA-256s above; check out the source
  pin. Use a direct USB data cable, awake Mac and the install venv. This is an
  own-loader update, no V15 bridge, `--force`, full erase or bootloader edit.
- [ ] Install the pinned Kidboy package using Kidboy's installer. Confirm it
  restarts with identity `FM-1_938`, **KIDBOY 0.1** splash, **KIDBOY FM-1** port.
  Identity alone cannot distinguish it from ChordBoy.
- [ ] **Upload the off-image speech bank**, with no song, key or button held:

  ```sh
  python3 tools/kid_speech_upload.py assets/speech/speech.cbsp --check
  python3 tools/kid_speech_upload.py assets/speech/speech.cbsp
  python3 tools/kid_speech_upload.py --info
  ```

  First command is offline; the other two require the authorized device.
  INFO must report valid, N=38, rate=11025, data CRC=`c1b23c66`. A missing bank
  gives one NO VOICE toast; it does not disable music. Power-cycle after upload
  and verify the toast is gone. Keep `assets/speech/ATTRIBUTION.txt` with copies.
- [ ] With no valid session, boot splash → SONGS card → SONGS. Turn PRESETS to
  each card, SELECT through all ten sounds and K1 through 50–150 %. ALGORITHM
  and K2–K4 do nothing; MASTER controls music, drums and speech volume.
- [ ] On every card test all 27 keys, including black keys and the rightmost:
  all 27 songs match the manual, same song key stops/another switches;
  LETTERS A–Z plus ABC; NUMBERS 0–25 plus Count to ten; PIANO F3–G5 chords and
  releases. ABC/Count end with cheer. Check songs with PIANO and two other
  sounds, and held chords while operating the controls.
- [ ] Test all twelve drums on every card and during a song. Hold them, mash
  keys/buttons for at least 30 s, switch cards mid-song and spin sound/speed
  wheels; no stuck note, dropout, frozen screen or reset. OCT− and OCT+ each
  stop songs, speech, notes and drums. Both OCT held 10 s stop only, no UBOOT
  or warning. Power-on calibration requires the separate 3 s hold/countdown.
- [ ] Stress CHOIR with a song at 150 % plus rapid drums, then rapidly switch
  into LETTERS and mash speech keys (the card switch intentionally stops the
  song). No dropouts or reset; LCD remains correct after releasing everything.
- [ ] At middle MASTER volume, judge all letters and 0–10 on the speaker,
  especially B/D/P/T/V/Z and F/S. Melody, drums and speech balance must be
  acceptable. Drum level 96, reverb send 10; speech gain 3072/4096 are starting
  values, not claimed hardware-tuned values. If changed, rebuild/re-pin/re-hash.
- [ ] Set a distinctive card, sound and speed; stop everything, release inputs,
  wait several quiet seconds, power-cycle. All three restore; no song/key is
  resumed. Corrupt-record default is already simulated, not a device mutation.
- [ ] Flash the saved **ChordBoy package** using its own installer. Confirm
  Will's keys, banks and sounds are intact. Flash this Kidboy package again:
  its saved session and the voice store return. Switching firmware is flashing
  the other package, never a menu or button gesture.
- [ ] Record both package paths/SHA-256s, speech SHA/CRC and INFO results,
  backup paths, device test results and any balance changes in the install
  thread. Preserve both firmware packages in `~/fm1-backups/`.
