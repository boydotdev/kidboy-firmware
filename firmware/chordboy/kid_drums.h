/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#ifndef CHORDBOY_KID_DRUMS_H
#define CHORDBOY_KID_DRUMS_H
#include "types.h"
#include "input.h"
extern const uint8_t cb_kid_drum_note[CB_BUTTON_COUNT];
extern const uint8_t cb_kid_drum_velocity[CB_BUTTON_COUNT];
extern const char cb_kid_drum_name[CB_BUTTON_COUNT][12];
/* Audio control boundary only. OCT buttons have note/velocity 0: stop controls. */
cb_result_t cb_platform_drum_enable(uint8_t on);
/* Load DRUM preset 0..3 (DRUM KIT, DEEP KIT, TIGHT KIT, PERC KIT) into the
 * enabled part: each card has its own kit (KID-MODE.md §5). Level and reverb
 * stay Kidboy's; CB_INVALID if disabled or out of range. */
#define CB_KID_DRUM_KITS 4u
cb_result_t cb_platform_drum_kit(uint8_t kit);
void cb_platform_drum(uint8_t note, uint8_t velocity);
uint8_t cb_platform_drum_active(void);
#endif
