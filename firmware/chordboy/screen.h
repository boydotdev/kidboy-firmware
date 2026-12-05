/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#ifndef CHORDBOY_SCREEN_H
#define CHORDBOY_SCREEN_H
#include "types.h"
#include "kid_screen.h"
/* Read-only snapshot, copied at a control boundary. No pointers into live voices.
 * The renderer never owns a note, reads MMIO, or writes storage. */
typedef struct {
    uint32_t notice_id;
    uint8_t toast; /* renderer-derived transient visibility */
    uint8_t active;
    uint32_t revision, held_pads;
    uint8_t owned_pitch_bits[16]; /* all 128 actual pitches */
    char message[48];
    cb_kid_screen_t kid;
} cb_screen_t;
#endif
