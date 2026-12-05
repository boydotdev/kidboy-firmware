# Kid Mode drums · task 2500

> **Since task 2507**: `firmware.c` composes `kid_drums.c` after `sound.c`, and
> Kidboy enables the kit on part 1 at boot and keeps it on (there is no adult
> mode to return to). `tests/kid_drums_test.c` disables it first to check that
> disable restores the muted power-on part. Wording below about wiring or
> "exit" is the history of task 2500.

> **Task 2540**: `cb_platform_drum_kit(0..3)` loads one of the DRUM engine's
> four presets (DRUM, DEEP, TIGHT, PERC KIT) into the enabled part, keeping
> Kidboy's level 96 and reverb 10; the app gives each card its own kit
> (KID-MODE.md §5). Enable still starts on DRUM KIT. The test checks every
> kit by name, that all twelve buttons sound in each, and the refusals.

`kid_drums.h` exports the exact API in KID-MODE.md §8. Include `kid_drums.c`
after `sound.c` when wiring Kid Mode (task 2503). All three calls run at the
audio control boundary. The module uses the existing part-1 track and engine
memory; it allocates no buffers. The ordinary composition does not include
the module yet.
After task 2503 adds that include, it should remove the standalone module
include from `tests/kid_drums_test.c` (the test already includes `firmware.c`
through the shared host composition).

The 14-entry button arrays contain 12 drum hits, then two zero entries for
OCT−/OCT+ (stop controls). Names, GM notes and velocities match §5 exactly.
Felucca supplies the STD `DRUM KIT`, lane reuse, hat choke and voice stealing.
No part 2 or non-drum SFX is added. Level starts at 96, reverb send 10,
distortion/chorus/delay sends zero; speaker balance remains task 2504's check.

Enable resets and claims part 1 synchronously, with no pending notes or fade.
Repeated enable preserves a ringing hit. Disable flushes all part-1 voices,
restores its muted power-on parameters and forgets its engine-memory claim.
Part 0 is untouched. Disabled hits, zero velocity, and notes outside GM 35–81
are ignored; velocity above 127 is clamped. Invalid enable values return
`CB_INVALID` without mutation. Hits call `trk_note_on` followed immediately
by `trk_note_off`, making drums preferred released-voice stealing candidates.
They never enter the output/MIDI ownership adapter.

One necessary seam correction is in `sound.c`: PANIC clears part-1 voice
records after `trk_all_off`, because released DRUM one-shots intentionally
ignore the synth release envelope. It keeps the kit enabled for the next hit.
Normal part-0 releases, engine fades and pending-note handling are unchanged.
Shared reverb/delay tails decay normally after disable/PANIC, as for ordinary
ChordBoy sounds; the drum voices themselves stop immediately. Integration
must include `cb_platform_drum_active()` in quiet detection, as specified.

## Verification

Run `tools/remote_build.sh` once for generated DSP headers, then
`tools/kid_drums_tests.sh`. The test composes the real host firmware and module,
runs UBSan, writes `build/kid/drums.wav`, and repeats at unsanitized `-O2` for
the kernel instruction counter used by `tests/regress.c`.

Checks cover all 14 map entries and 12 audible hits/lane identities; STD kit,
level/sends; disabled no-op; immediate voice cleanup; silence after shared FX
tails; lane-mate reuse and open-hat choke; no MIDI emission with USB configured;
exit preserving part 0; PANIC/re-hit; and part-0 deferred notes during a sound
change. One hundred bursts of all 14 entries preserve four held voices (or the
engine's lower cap) across every browsable engine and stay within eight budget
units. Drum tails retire without PANIC within the test's 16-second bound.
Eight held adult notes allow the first drum to take one non-bass voice;
subsequent hits steal drums, preserving the seven remaining held notes. Felucca
may briefly retain stage-4 fade voices outside those eight budget units.

Measured on the Mini, 2026-10-17: PIANO melody + three harmony notes + four
drums, re-hit every 64 blocks, **1,133 instructions/sample**; the heaviest
single-part browsable-engine preset at eight voices (engine caps apply),
PHASE/WIRE, **1,904 instructions/sample**. The mixed case is **59.5%** of that
cost. This is a host instruction comparison, not a device CPU-load measurement.
The method settles for 0.5 s and counts 1 s, scanning every factory preset of
the browsable engines without modifying the existing CPU baseline.

The 32.2-second stereo WAV plays each drum once in physical row order, then
Twinkle over a chord/drum groove on SOFT PAD and PIANO. It uses the real DSP,
the configured reverb and master level, and contains no clipped samples.
It is attached to task 2500; hardware listening remains for installation.

`AC79_SDK=$HOME/.cache/chordboy-firmware-sdk tools/host_tests.sh` passes in full,
including `tools/chordboy_tests.sh`, all 98 unchanged DSP golden renders,
voice/routing and CPU gates, protocol/storage fuzzing, target render-loop
budgets, engine-memory comparisons and browser/native audio equivalence.
macOS uses the documented UBSan replacement for ASan. The optional DaisySP
reference comparison is skipped because that separate checkout is absent.

## Device budget

Same Lenovo, SDK and default features, via `tools/remote_build.sh`:

| Build | App | RAM including alignment | Pool |
| --- | ---: | ---: | ---: |
| Clean spec main `3f7faa9` | 359,888 B | 61,444 B | 311,224 B |
| Module retained by temporary control wiring | 360,596 B | 61,460 B | 311,224 B |
| Wired delta | **+708 B** | **+16 B** | **0 B** |
| Final ordinary composition (module not yet wired) | 359,912 B | 61,444 B | 311,224 B |

The final ordinary build costs **24 B** of app code for the PANIC flush, with
no RAM or pool growth. Its device gates also pass.

The temporary `firmware.c` wiring includes the module after `sound.c` and
references enable with a runtime flag, mapped hit/velocity/name with a runtime
button index, and active detection. This retains all public code and tables
through linker GC. It is removed before landing; task 2503 owns final wiring.
The delta includes that measurement wiring and the PANIC change. Logs and ELF
are saved as `build/kid-drums-{baseline,wired}-build.log` and
`build/kid-drums-wired.elf`.

Wired spare capacity: app **220,968 B**, RAM **12,268 B**, pool **57,416 B**.
All image/startup/alignment, RAM-call and MMIO gates pass; RAM code remains
916 instructions/no calls and core-1 code 50 instructions/only its job called.
No hardware was contacted, enumerated or flashed.
