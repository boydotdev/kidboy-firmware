# Kid Mode speech bank (task 2501)

> **Since task 2507**: the upload gate no longer has a Kid Mode or BLE term —
> Kidboy is always the kid app and has no BLE. BEGIN/WRITE/COMMIT need
> `cb_platform_quiet()`, no held key or button, no song playing, no queued input
> or MIDI, no update request, no session restore and no backup lease; the
> uploader shares the backup scratch (`cb_transfer`, 1,024 B). `boot.c` binds
> the store before audio and polls the lease. The "integration contract" below
> is the history of task 2501 and is implemented as described, minus those terms.

> **Task 2540, numbers 11–25 built in.** NUMBERS now speaks every number. The
> external bank has ~12 KB spare and fifteen more numbers need ~51 KB, so they
> are a const table in the application (`kid_speech_numbers.h`, ids
> `CB_SPEECH_N11..N25` = 38..52, after `CB_SPEECH_CLIPS`); the app slot has
> >200 KB spare since Kidboy dropped BLE. `cb_speech_play` plays them through
> the same decoder, fade and gain, whether or not a bank is bound; the CBSP
> format, uploader and 38-clip bank are unchanged. Source: four ElevenLabs takes
> ("Eleven. Twelve. … Twenty-five.") with Little Racers' voices, model, settings
> and mixing recipe, retained with requests/alignments in
> `assets/speech/numbers/`. `PYTHONPATH=tools tools/gen_speech_numbers.py --mix`
> rebuilds `source/11..25.mp3` offline; the default run encodes the header and
> `--check` (in `kid_speech_tests.sh`) rejects drift. ElevenLabs Scribe v2
> transcribed a shuffled run of the decoded ADPCM clips correctly, all 15.

The 38 ElevenLabs clips are in `assets/speech/source/` byte-identical to Little
Racers. `manifest.json` records source/ADPCM SHA-256, ids, sample counts and
extents. Credit and non-commercial terms are in `assets/speech/ATTRIBUTION.txt`.
No ka-chow, buzzer or other effects are included. The already normalized
−20 LUFS sources retain their level, as KID-MODE.md specifies.

## Reproduce and verify

```sh
python3 tools/gen_speech.py
python3 tools/gen_speech.py --check --rebuild
./tools/kid_speech_tests.sh
python3 tools/kid_speech_upload.py --check
```

FFmpeg converts to mono 11,025 Hz signed PCM; the trim and cheer fade match the
spec measurement exactly. Felucca's unmodified `sampleio.ima_encode` produces
zero-state, low-nibble-first IMA ADPCM. The cache key includes all source hashes,
generator/codec source, FFmpeg version and Python version. `--rebuild` bypasses
the cache; `--check` compares every generated bank/clip/manifest byte.

| Item | Bytes |
| --- | ---: |
| ADPCM data | 90,197 |
| Index | 304 |
| Measured payload + index | 90,501 |
| Data allowance / spare | 102,400 / 12,203 |
| Header record, including CRC | 332 |
| Header sector + actual data (`speech.cbsp`) | 94,293 |
| Reserved flash slot | 106,496 |

Data CRC-32: `c1b23c66`. Slot: `0xC2000–0xDBFFF`; data starts at `0xC3000`.
The generator guards against `FSMP` at absolute `0xC8000`, including a magic
sequence spanning two clips. No speech bytes go in the application image.

## Integration contract for 2503

Include `speech.c` before `app.c`; include `speech_upload.c` **after** `backup.c`
and before `ota.c`. The latter supplies `FELUCCA_APP_SYSEX`, dispatches speech
and backup commands, and refuses backup commands while speech owns the existing
`cb_transfer` scratch buffer. Do not replace that dispatcher with a plain OR:
that would remove reciprocal exclusion. Both upload and autosave exclusion use
`cb_backup_busy`. Call `cb_speech_upload_poll()` each main-loop service tick so
a silent sender releases its lease after ten seconds, without needing a new
SysEx request. `cb_speech_upload_busy()` exposes the lease if needed.

`CB_SPEECH_UPLOAD_KID_ACTIVE()` defaults to `cb_kid_active()`.
For a BLE composition define `CB_SPEECH_UPLOAD_BLE_ACTIVE()` to the actual
runtime **or pending startup** state before including `speech_upload.c`;
the module deliberately fails compilation if a `CHORDBOY_BLE=1` build omits
that gate. The private BLE lineage currently has `cb_ble_runtime_active` /
`cb_ble_runtime_requested`; verify names when rebasing. `cb_platform_quiet()`
continues to refuse USB capture/voices. Physical/queued inputs, restoration,
backup and bank operations also guard BEGIN. Flash-unavailable returns
`CB_UNAVAILABLE` without writes.

After the plain XIP window is initialized, before starting audio:
`cb_speech_bind(fm1_xip_ptr(CB_SPEECH_BASE), CB_SPEECH_SIZE)`.
Missing/invalid bank leaves speech unbound; `cb_speech_ready()` is false and
`cb_speech_status()` returns `NO VOICE` (the boot toast). Letters still work silently.
A valid bank returns `VOICES READY`. No data copy/allocation is needed.

`cb_speech_play(id)` / `cb_speech_stop()` run at the audio control boundary or
under `cb_platform_lock`. In the existing observe hook, **before** quiet
observation, call `cb_speech_render(out, n, song.master_q12)`. Its output pointer
must be mutable. This hook is after USB audio capture, so speech goes only to
the DAC. Idle render returns after its busy check. It uses the 44,100 Hz render
rate, fixed quarter-sample interpolation, gain 3072/4096, bounded 32-bit math,
no heap and no voice/pool allocation. At most one ADPCM nibble is decoded per
four output frames (two to prime a newly started clip).

A replacement freezes the last emitted mono sample, ramps it to exact zero in
64 output frames, then starts the latest requested clip. Repeated requests do
not restart/extend the fade. Stop cancels any pending clip. Natural completion
uses the same short tail ramp. The cut's mono delta is bounded by 512 before
gain; continuing the old waveform during a fade would not provide that bound.
All real source onsets decode from predictor zero and begin within ±11.

`cb_speech_bind` validates and unbinds first; call it at boot before audio
starts (or with audio stopped). Live uploads call the private validator while
speech stays unbound, then publish under a short lock. Do not hold the IRQ
lock across a whole 90 KB CRC pass or mutate an active XIP bank.

## Upload (final install task only)

```sh
python3 tools/kid_speech_upload.py assets/speech/speech.cbsp --check
# Only after Will authorizes device work in task 2505:
python3 tools/kid_speech_upload.py assets/speech/speech.cbsp
python3 tools/kid_speech_upload.py --info
```

The tool validates the whole file before importing/opening MIDI, then uses the
existing backup framing and installer transport. It does not install firmware,
reset, or retry a mutation. BEGIN requires Kid Mode/BT off and quiet inputs. Its quiet check runs outside
the short lease lock (the platform IRQ helper is not nestable); an audio
activity revision comparison inside the lock rejects activity in the gap.
Data pages go first, then 332 header bytes in two pages, then COMMIT. For the
format's general 1–64 clip range the header can require up to three pages.
WRITE stages header pages in the existing 3,080-byte backup buffer. COMMIT
checks the staged header, BEGIN length/CRC, and flash data before programming
any header; it writes the CRC/table page first and the magic page last, then
revalidates the real XIP record before binding. Interrupted writes are silent
or leave the exact valid bank; COMMIT is never sent again after a lost ACK.
ABORT/timeout end the lease and leave an incomplete bank unavailable.

## Verification and budgets

Measured from main `6d53449` with `tools/remote_build.sh` on the Lenovo. An
uncommitted composition in `firmware.c` included speech, wired init/poll and
the observe hook, and supplied a Kid Mode-off stub; it was restored afterwards.
No application, input, boot, renderer, HAL or platform file is part of this
module change. Task 2503 owns the real runtime wiring.

| Resource | Baseline | Speech composed | Delta |
| --- | ---: | ---: | ---: |
| App image | 359,912 | 363,156 | +3,244 |
| RAM .data+.bss | 61,444 | 61,540 | +96 |
| Pool | 311,224 | 311,224 | 0 |
| Spare app | 221,652 | 218,408 | |
| Spare RAM | 12,284 | 12,188 | |
| Spare pool | 57,416 | 57,416 | |

All target gates passed: app/startup/alignment, RAM/pool, RAM-call audit
(916 instructions, no calls), core-1 audit (50 instructions), MMIO only in HAL.
Only main-loop validation/upload functions use `minsize`; audio code retains
`-Os`. The 3,244 B module delta replaces the spec's 2.5 KB estimate. It uses
96 of the shared 1,024 RAM bytes, zero pool, and 3,244 of the aggregate 14,000
code bytes (10,756 remain). The complete Kid Mode/BLE gate is still 2503/2504's
responsibility. Unwired normal ChordBoy remains unchanged.

The strict C11/UBSan suite compares all 38 decoded clips with an independent
Python `sampleio`-table decoder, every interpolation frame, odd last nibbles,
exact end cursors, ramps/repeated cutovers/stop, master zero/full/half, bus
addition/clamp, malformed extents/header/data CRC and erased stores. A fake
NOR HAL runs the real upload handler through refusals, sector erases, page
contiguity, scratch exclusion, data CRC failure, I/O failure, abort, lease
expiry, every upload-page interruption and every programmed header-byte cut.
The full `AC79_SDK=$HOME/.cache/chordboy-firmware-sdk tools/host_tests.sh`
and `tools/chordboy_tests.sh` passed, including native/WASM audio equality and
target-cost gates. macOS uses the repository’s UBSan substitute for ASan.
The speech test also asserts that BEGIN never nests the quiet/lease locks and
refuses an intervening audio revision. Python tests check source hashes, deterministic assets, forced FSMP collision,
packed MIDI order/acks/timeouts/no retries and 1/38/64-clip headers.

`build/kid-speech/speech-demo.wav` is A B C 1 2 3 cheer through the C decoder
and actual host DSP/master, at the firmware's default half master level.
`speech-all.wav` contains all 38. Both are attached to task 2501, along with
`speech-ab.wav` (each clip at 8 kHz then 11.025 kHz) reproduced by the original
measurement tool. Hardware intelligibility/balance remains task 2505's check.
No FM-1 was contacted, enumerated, probed or flashed.
