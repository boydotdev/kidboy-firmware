# Kid Mode songs (task 2499)

> **Since task 2507** (Kidboy is the only application): the player no longer
> links ChordBoy's chord core. `kid_songs.c` carries its own 16-entry close
> root-position voicing table (`cb_kid_quality`), which produces exactly the
> notes `cb_chord_build(48 + root, CB_CLOSE, octave/spread/inversion 0)` did, so
> the data, timings and WAVs below are unchanged. The player runs in
> `cb_app_control()` on raw frames. Mentions of "the ChordBoy suite/build" below
> are the history of task 2499.

> **Task 2540** (Will, private build): nine titles were swapped for modern or
> doubtful-PD favourites (Wheels on the Bus, I'm a Little Teapot, If You're
> Happy, Five Little Ducks, Ten in the Bed, Down by the Bay, A-Tisket
> A-Tasket, Baby Beluga, I Like to Move It), then Hot Cross Buns and Brahms'
> Lullaby for Life Is a Highway and Monsters, Inc. (both from Hooktheory
> TheoryTabs; the Monsters theme is simplified, see its `source`); Frère Jacques and Humpty Dumpty
> moved to black keys, and the ABC record now shows W on "dou-ble-u", X on
> the next F and Y / Z on "Y and Z" (they used to run one note ahead). Each
> record's `source` names its transcription; I Like to Move It has no notated
> source and is the chant hook by ear. `tests/kid_songs_generator_test.py`
> checks every ABC letter against its sung note. Tables: 4,688 / 6,144 B.

`banks/songs.json` is the readable source for the spec's exact 27-pad roster,
ABC (27) and COUNT TO 25 (28; COUNT TO TEN until task 2540). Every record has a key, tempo, metre, pickup,
source attribution, melody and independently arranged block chords. Ants uses
C **minor**; the other C/F/G tonics are major. No doubtful/benched title was
substituted into the roster. Melodies use the familiar nursery variants, with
one verse or chorus and no lyrics or modern accompaniment copied into the data.
Rock-a-bye uses even quarters; ornaments and tied endings are simplified to the
source language's note/rest durations. All melody pitches are G3–C6.

Run `python3 tools/gen_songs.py` after source edits. Per KID-MODE §3/§9, the
committed output is `firmware/chordboy/kid_songs_data.h`; the ChordBoy branch
of `build.py generate()` checks it. `--check` parses all records, checks bars,
pickups, chord duration, pitch/title limits and the full table cap, round-trips
every record through canonical text, then rejects drift. `--output PATH` can
also produce an identical copy under `build/gen/`. The byte format has no tie
opcode: accompaniment changes must coincide with melody attacks/rest starts;
explicit chord durations make this unambiguous in 3/4. Half-bar changes are
supported as well as whole bars. Chord qualities are major, minor, dominant 7,
major 7 and minor 7, using the pure chord core's modifier bits.

The public API is exactly KID-MODE §8. One control-boundary caller owns each
player. Call `cb_kid_song_advance(player, raw_frames)` at 44,100 Hz even when an
external clock is selected and absent. The accumulator uses
`frames * bpm * percent` against 22,050,000; this is algebraically the spec's
12 ticks/quarter with **no per-block truncation**. Chunks of at most 4,096 frames
keep all intermediates below 2^32, including a `UINT32_MAX` advance. No absolute
frame timestamp is kept, so timestamp wrap cannot affect playback.

Reserve owners 24–27 in `cb_output_sink()` and pass base 24. Melody uses 100
velocity, harmony 64; all chords come from `cb_chord_build(48 + root, … CB_CLOSE)`.
The lowest 0–3 notes are kept. A chord is released one tick before a chord
change or downbeat; coincident chord events/downbeats produce **one** new
strike. Pickup downbeats are aligned after the pickup. Melody release is
`duration - max(1, duration/8)`. Sound changes need no special player action:
ownership survives the patch fade. After a real output PANIC, call `forget`;
it emits nothing and retains the clock/cursor/chord selection. Stop emits
recorded offs, is idempotent, and never invokes the completion hook.

Songs play once. Natural completion stops and releases everything, leaves
progress 255 and calls `done(song, cheer)` once. ABC shows A–Z in order, without
speech over its melody; COUNT says and shows 0–25 (11–25 from the built-in clips). Both request cheer in `done`.
The integration owner supplies speech/show/beat/done hooks (each may be null)
and decides what to draw after completion. Hook/sink callbacks must not
re-enter or mutate the player.

## Verification and evidence

`sh tools/kid_songs_tests.sh` checks generation/drift, runs the pure player with
UBSan and a recording sink, then composes `chordboy_web.c` + `kid_songs.c` to
render **all 29 songs on PIANO and SOFT PAD** through real output ownership,
voices, FX and master DSP. No mock synth or MIDI device is used. Every other
record selects an absent external clock to verify raw-frame independence.
`--unit-only` skips DSP rendering. The integration task should add this script
to the shared host runner (KID-MODE §9 reserves `host_tests.sh` to that task).

Tests cover Twinkle's first-bar on/off times in individual frames at 50/100/150%,
Happy Birthday's pickup, compound beats, downbeat/half-bar gaps, all harmony
caps, invalid starts, restart/stop, PANIC forget and continued playback,
SAY/SHOW/cheer ordering, progress, every record ending with balanced
owner/pitch claims, and 132 BPM at 150% with a `UINT32_MAX` frame advance.
Source tests exercise accidentals across octaves, dotted/triplet durations,
all chord qualities, invalid metadata/bars/ranges, the actual byte cap and
stale-output rejection.

Ignored artifacts: `build/kid/songs/00-piano.wav` … `28-piano.wav` and
`00-pad.wav` … `28-pad.wav`, `manifest.json` (duration/peak/RMS/clip count), and
`all-songs-excerpts.wav` (ten seconds per PIANO record, in pad order then
ABC/COUNT). Every WAV has nonzero output, no clipped samples, a duration within
one 32-frame control block of the score, and no surviving output claims.
WAVs have native-rate 44.1 kHz mono audio (stereo averaged), no normalization,
and a one-second release tail. COUNT is instrumental in this module harness;
its speech/cheer hooks are tested separately. Perceptual listening could not
be performed by this session: the audio tool explicitly rejected audio input.
Score-comparison and frame/event checks were performed; listening remains a
release-candidate acceptance check, with full WAVs delivered to the thread.

## Bytes

| Allocation | Bytes | Allowance |
| --- | ---: | ---: |
| Byte stream | 3,130 | |
| 29 index records | 232 | |
| 29 × 24-byte titles | 696 | |
| **All song tables** | **4,058** | **6,144** (2,086 spare) |
| Player code, standalone JieLi `-Os` object | 1,196 | 1,500 estimate |
| Player state, per instance | 64 target / 96 host | ≤ 96 |
| Module static RAM / pool | 0 / 0 | |

The standalone target object has no 64-bit arithmetic helpers; its only
external dependencies are `cb_chord_build` and the existing `memcpy` (for
copying the small sink/hooks). A temporary include plus one 64-byte player
instance in the isolated remote build copy, based on `3f7faa9`, measured **365,148 B app** (baseline 359,888, **+5,260 B**),
**61,508 B RAM** (12,220 spare, **+64 B**) and **311,224 B pool** (57,416 spare,
unchanged). App spare is 216,416 B. The full target app/RAM/pool, RAM-call and
MMIO gates pass. This fixture does not run the player; it measures its retained
code/data/state. The local/committed composition was never edited and does not
include or call the module, so Kid Mode OFF has no app/RAM change from this task.

Validation: `tools/kid_songs_tests.sh` passes all source,
pure-player and 58 real-DSP render checks. `AC79_SDK=$HOME/.cache/chordboy-firmware-sdk tools/host_tests.sh` reports **ALL HOST TESTS PASSED**, including the existing
ChordBoy suite, 98 unchanged DSP goldens, both engine-reference runs and
88,200-frame native/WASM equality. The host uses the repository's documented
macOS UBSan substitution for ASan. The regular remote ChordBoy build passes
all gates at **359,912 B app**, **61,444 B RAM** and **311,224 B pool** after
rebasing onto the drum/speech tasks. The 24-byte increase from the initial
359,888-byte baseline is the drum task's part-1 PANIC flush in `sound.c`;
this song task changes no compiled runtime seam. Existing ChordBoy tests were
rerun after that rebase.
