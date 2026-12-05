/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#ifndef CHORDBOY_PLATFORM_H
#define CHORDBOY_PLATFORM_H
#include "types.h"
/* These hooks are called only at the audio control boundary, except locking,
 * cb_platform_quiet() and the audio revision (main loop). */
void cb_platform_note(uint8_t on, uint8_t note, uint8_t velocity);
void cb_platform_midi(uint8_t status, uint8_t a, uint8_t b);
void cb_platform_silence(void);
uint32_t cb_platform_audio_revision(void); /* catches brief activity between service polls */
uint8_t cb_platform_quiet(void); /* main-loop snapshot: no owners, live voices, drums or speech */
/* Factory polyphonic preset on Felucca part 0, through its bounded crossfade. */
cb_result_t cb_platform_sound(uint8_t engine, uint8_t preset);
const char *cb_platform_preset_name(uint8_t engine, uint8_t preset); /* 0 if out of range */
void cb_platform_bend(int16_t value);
void cb_platform_cc(uint8_t cc, uint8_t value);
uint32_t cb_platform_lock(void);
void cb_platform_unlock(uint32_t state);
#endif
