/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#ifndef CHORDBOY_OUTPUT_H
#define CHORDBOY_OUTPUT_H
#include "types.h"
/* Audio-context adapter: engine voice budget/stealing and MIDI share ownership.
 * Aggregate owner claims by pitch: the final release alone emits note-off.
 * retrigger=1 permits an explicit pluck of an already-owned pitch.
 * Panel owners (1..27) also send on MIDI channel 1 (USB); incoming USB/TRS notes
 * play the sound on every channel without echoing to their source. */
#define CB_OUTPUT_CHANNEL 0u
cb_note_sink_t cb_output_sink(void);
void cb_output_midi(uint8_t source, uint8_t status, uint8_t d1, uint8_t d2);
void cb_output_panic(void); /* local voices, sustain, queues and MIDI CC64/123/120 */
void cb_output_pitches(uint8_t bits[16]); /* logical local claims, including stolen voices */
#endif
