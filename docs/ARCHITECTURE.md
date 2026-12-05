# Kidboy architecture

Kidboy is one Felucca 1.6.1 application compiled as a single translation unit
(`firmware/chordboy/firmware.c`; the composition order is in
[KID-MODE.md §9](KID-MODE.md#9-composition)). Felucca supplies the hardware
layer, startup, audio engine (voices, parts, FX, master), USB/TRS MIDI, USB
audio, storage and the update loader; Kidboy supplies the toy.

## Three contexts

| Context | Runs | Owns |
| --- | --- | --- |
| **TIMER5 ISR** (10 kHz) | Felucca's panel scan, ms clock, USB/UART polls | raw key/button/encoder latches (`fm1_in`), MIDI in ring |
| **Audio control block** (`events_block` in `clock.c`, once per audio block inside the ALNK0 render) | MIDI in → `cb_output_midi`; `cb_app_control(frames, ms)`: drains the bounded input queue into `cb_kid_event`, advances the song player on the raw frame count, NUMBERS dots, note timers, splash/toast timers, publishes the snapshot; then the engines, deferred notes and the MIDI out spool | all Kid state (`cb_kid`, the session copy), note ownership (`output.c`), Felucca parts 0 (sound) and 1 (drums), the speech player |
| **Main loop** (`boot.c`, 15 ms ticks) | panel poll → `cb_input_panel_edges` (whole events into the queue), backup/upload SysEx and leases, `cb_app_service` (quiet KBS1 save), OTA service, `cb_draw` | flash transactions, the display |

The main loop never touches musical state directly: input crosses the boundary
as queued events, a USB session restore as a flag the control block applies,
and the renderer reads a snapshot copied under the IRQ lock (`cb_app_screen`).
A queue overflow becomes a PANIC event that also re-reads the held masks.

## Sound path

Panel owners (1..27) and MIDI owners (0x100+) claim pitches in `output.c`;
the first claim of a pitch starts a Felucca note on part 0 and the last release
stops it, so a song, a letter blip and a held piano key can share a pitch
safely. Panel-owner notes are mirrored to USB MIDI channel 1. Owners in use:
blip 1 (letters/number dots), piano pad+1, song melody 24 and harmony 25..27.
`cb_platform_sound()` loads a factory poly preset with Felucca's four-block
crossfade; notes requested during the fade are deferred (`sound.c`). Drums are
one-shots on part 1 (`kid_drums.c`), local only. Speech is mixed after the
master in the audio observe hook (DAC only, not USB capture). PANIC
(`cb_app_panic`) = `cb_output_panic` (all claims, both parts' voices, MIDI
cleanup) + forget/stop the song + stop speech.

## Persistence and protocols

One KBS1 record via Felucca's A/B store, a 0x60 object protocol limited to that
record, and the 0x62 speech uploader that writes the CBSP store at 0xC2000; see
[PERSISTENCE.md](PERSISTENCE.md) and [KID-SPEECH.md](KID-SPEECH.md). Flash work
happens only in the main loop, guarded by quiet checks; `cb_flash_busy` pauses
the control block for the transaction so no input is lost.

## Display

Eight 32-row strips rendered into Felucca's DMA canvas from the snapshot only;
a strip is sent when its pixel hash changed, so idle screens cost nothing and a
letter change stays within one frame (KID-SCREENS.md). The boot splash runs for
1.2 s from Felucca's display start.

## Host and WASM

`web/emu/chordboy_web.c` compiles the same composition with Felucca's host HAL
(no flash/OTA): it powers `tools/chordboy_host.sh`, every host test that
includes it, and the WebAssembly build used by `tools/chordboy_capture.mjs` and
the emulator page. Speech can be loaded into a host buffer before boot.
