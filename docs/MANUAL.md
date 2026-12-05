# KIDBOY 0.1 — parent guide

Kidboy turns the FM-1 into a toy for a small child. Pick one of four cards,
play the keys and add drums. There are no menus or editable sounds. Switch it on and hand it over.

![The four cards](../design/kid/sheet.png)

## What the controls do

| Control | What happens |
| --- | --- |
| **PRESETS** wheel (the big one) | Changes the card: **SONGS → LETTERS → NUMBERS → PIANO** (and round again). The card's picture shows for a moment; anything playing stops, and the buttons switch to that card's drum kit. |
| **SELECT** wheel | Changes the sound: piano, music box, marimba, organ, flute, robot, choir, kalimba, strings, sax, electric piano, soft keys, jazz organ, harp, soft pad, dream pad, cloud pad. A song keeps playing on the new sound. |
| **MASTER** knob | Volume. |
| **K1** knob | Song speed, 50 % to 150 % (shows *SPEED 80%*); it also sets how fast NUMBERS counts its dots. |
| The 27 piano keys | Depend on the card (below). |
| The 12 buttons (two rows) | Drums, on every card, each card with its own kit: toms, congas, claves, cowbell (top row); kick, snare, closed and open hi-hat, clap, crash (bottom row). |
| **OCT−** or **OCT+** | Stop everything: song, voice, notes and drums. |
| **ALGORITHM**, **K2**, **K3**, **K4** wheels | No action on any card. |

## The cards

- **SONGS** — every key plays a nursery song (Twinkle Twinkle on the leftmost
  key, Rock-a-bye Baby on the rightmost). Press the same key again to stop, or
  another key to switch. Todo Boy bobs along and the title shows on screen.
- **LETTERS** — keys 1–26 show a giant letter A–Z, say its name and play a
  note. The rightmost key sings the ABC song, showing each letter.
- **NUMBERS** — the leftmost key is 0, the next is 1, up to 25; each says
  its number and lights
  that many dots one by one, each with a note. The rightmost key counts all the way to 25.
- **PIANO** — every key plays its real note (F to G, two octaves) and shows its
  name; the white keys are the C major scale.

Any key on LETTERS, NUMBERS or PIANO stops a running song first. Kidboy
saves the card, sound and speed after at least 1.5 seconds of quiet (longer
while sound tails fade). Release all keys/buttons, stop the song and wait a
few seconds before switching off. It wakes on the saved card. Volume follows
MASTER and is not saved. With no valid save it starts on SONGS / PIANO / 100 %.

## Every key, left to right

Key numbers here start at **1**, including black keys. The PIANO column gives
the actual pitch. On SONGS, LETTERS and NUMBERS a short tap is enough; letting
go does not cut the song, spoken word or dot count short. On PIANO, hold to
sustain and release to finish; several keys make a chord.

| Key | PIANO | SONGS | LETTERS | NUMBERS |
| ---: | --- | --- | --- | --- |
| 1 | F3 | TWINKLE TWINKLE | A | 0 |
| 2 | F#3 | LIFE IS A HIGHWAY | B | 1 |
| 3 | G3 | OLD MACDONALD | C | 2 |
| 4 | G#3 | THREE BLIND MICE | D | 3 |
| 5 | A3 | MARY HAD A LITTLE LAMB | E | 4 |
| 6 | A#3 | FIVE LITTLE DUCKS | F | 5 |
| 7 | B3 | HAPPY BIRTHDAY | G | 6 |
| 8 | C4 | ROW YOUR BOAT | H | 7 |
| 9 | C#4 | DOWN BY THE BAY | I | 8 |
| 10 | D4 | ITSY BITSY SPIDER | J | 9 |
| 11 | D#4 | TEN IN THE BED | K | 10 |
| 12 | E4 | JINGLE BELLS | L | 11 |
| 13 | F4 | LONDON BRIDGE | M | 12 |
| 14 | F#4 | FRERE JACQUES | N | 13 |
| 15 | G4 | BINGO | O | 14 |
| 16 | G#4 | HUMPTY DUMPTY | P | 15 |
| 17 | A4 | IF YOU'RE HAPPY | Q | 16 |
| 18 | A#4 | THE ANTS GO MARCHING | R | 17 |
| 19 | B4 | I'M A LITTLE TEAPOT | S | 18 |
| 20 | C5 | WHEELS ON THE BUS | T | 19 |
| 21 | C#5 | A-TISKET A-TASKET | U | 20 |
| 22 | D5 | BABY BELUGA | V | 21 |
| 23 | D#5 | ODE TO JOY | W | 22 |
| 24 | E5 | I LIKE TO MOVE IT | X | 23 |
| 25 | F5 | THIS OLD MAN | Y | 24 |
| 26 | F#5 | MONSTERS, INC. | Z | 25 |
| 27 | G5 | ROCK-A-BYE BABY | ABC song | Count to 25 |

## Every button, on every card

These labels are printed on the panel; each press strikes once. A long hold
adds no other action. The same drums work over a song or piano notes. Each
card has its own kit: SONGS the standard DRUM KIT, LETTERS the PERC KIT,
NUMBERS the TIGHT KIT and PIANO the DEEP KIT. A button keeps its job (kick,
snare, hats …) in every kit; the sound changes. The table names the SONGS kit.

| Top row | Drum | Bottom row | Drum |
| --- | --- | --- | --- |
| FX | Low tom | HOME | Kick |
| SEL | High tom | SAVE | Snare |
| ENV | High conga | ARP | Closed hi-hat |
| LFO | Low conga | SEQ | Open hi-hat |
| EDIT | Claves | PLAY | Clap |
| GLO | Cowbell | REC | Crash |

OCT− and OCT+ each stop everything on all four cards. Both together also
stop; they never change card or enter update mode during play. Turning
PRESETS stops the old card immediately, even with keys held. SELECT and K1
work on every card: SELECT changes the instrument, K1 changes the speed used
by nursery songs, ABC and Count to 25. Their names are on screen; K1 shows
a temporary speed percentage. MASTER changes the overall volume, including
speech and drums.

## Good to know

- **Voices.** The spoken letters and numbers live in their own store on the
  FM-1. If it is missing the screen says *NO VOICE* at start-up and everything
  else still works. The bank is **not inside the firmware package**. After
  Kidboy is installed, the authorized install task loads it once, while the
  unit is quiet and no key/button is held:

  ```sh
  python3 tools/kid_speech_upload.py assets/speech/speech.cbsp --check
  python3 tools/kid_speech_upload.py assets/speech/speech.cbsp
  python3 tools/kid_speech_upload.py --info
  ```

  Run those from the Kidboy source directory. INFO should report valid,
  38 clips, 11,025 Hz, data CRC `c1b23c66`. The first command checks the file
  offline; the other two contact the unit. The bank survives Kidboy/ChordBoy
  firmware swaps. [INSTALL.md](INSTALL.md) has the full install instructions.
- **Nothing to break.** Mash keys or hold drum buttons: they keep their
  musical roles. Both OCT buttons together stop the sound. No play gesture
  opens settings or update mode.
- **Calibration** (only if buttons are mislabelled): hold OCT− and OCT+ while
  switching on and keep holding for 3 seconds until the countdown finishes.
- **MIDI.** A USB computer sees *KIDBOY FM-1*. Song, letter, number and piano
  notes go out on MIDI channel 1 (drums and voices stay inside); notes sent to
  the FM-1 play its current sound.
- **Back to ChordBoy.** The FM-1 holds one firmware at a time. Installing
  the **ChordBoy firmware package** again (from `~/fm1-backups/`, using
  ChordBoy’s installer as described in [INSTALL.md](INSTALL.md#back-to-chordboy))
  replaces Kidboy and brings back its keys and banks exactly
  as they were; Kidboy never touches them.

Kidboy 0.1 runs on Felucca 1.6.1 by Leo Kuroshita / Hügelton Instruments
(GPL-3.0). Voices: elevenlabs.io (free plan, non-commercial family use).
Songs: traditional, public-domain and (private build) a few modern kids' songs; sources per song in KID-MODE.md §4. Full credits: [CREDITS.md](../CREDITS.md).
