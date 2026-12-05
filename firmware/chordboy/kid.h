/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#ifndef CHORDBOY_KID_H
#define CHORDBOY_KID_H
#include "input.h"
#include "kid_screen.h"
/* The Kidboy application (docs/KID-MODE.md §5-§8). The audio control context
 * owns all state; app.h is the platform-facing seam (init/control/service/screen). */
#define CB_KID_OWNER_BLIP 1u  /* LETTERS note and NUMBERS dot notes */
#define CB_KID_OWNER_SONG 24u /* song melody 24, harmony 25..27; PIANO uses pad + 1 */
#define CB_KID_SPEED_MIN 50u
#define CB_KID_SPEED_MAX 150u
typedef struct { uint8_t engine, preset, harmony; char name[11]; } cb_kid_sound_t;
extern const cb_kid_sound_t cb_kid_sounds[CB_KID_SOUNDS];
extern const uint8_t cb_kid_card_kit[CB_KID_CARDS]; /* card -> DRUM preset (button kit) */
uint8_t cb_kid_event(const cb_event_t *, uint32_t ms); /* control boundary: 1 = consumed */
void cb_kid_snapshot(cb_kid_screen_t *);           /* control boundary or under the control lock */
/* Power-on calibration (raw OCT- + OCT+ at the end of the boot scan):
 * 0 boot normally, 1 keep waiting (3 s hold), 2 calibrate. */
uint8_t cb_kid_calibration(uint8_t both, uint32_t held_ms);
#endif
