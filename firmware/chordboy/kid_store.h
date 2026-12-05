/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#ifndef CHORDBOY_KID_STORE_H
#define CHORDBOY_KID_STORE_H
#include "types.h"
/* Kidboy's only persisted record, "KBS1" (docs/PERSISTENCE.md):
 *   0 "KBS1", 4 version 1, 5 flags 0, 6 LE16 size 16,
 *   8 card 0..3, 9 sound 0..9, 10 speed 50..150 (step 10), 11 reserved 0,
 *  12 LE32 CRC-32 (IEEE) of bytes 0..11.
 * Felucca's commit-last A/B store keeps it in the autosave pair 0xE5000/0xE6000,
 * which ChordBoy never uses. ChordBoy's CBKB/CBS1/CBO1/CBSQ/CBRT/CBUS objects and
 * user patch banks are never read, written or erased by this firmware. */
#define CB_STORE_KID 64u      /* backup protocol object id (distinct from ChordBoy's 0..31) */
#define CB_KID_RECORD_SIZE 16u
typedef struct { uint8_t card, sound, speed; } cb_kid_session_t;
/* Main loop only. 0 = success, like Felucca's st_save; -1 refused/failed. */
int cb_store_read(uint8_t object, void *data, uint32_t capacity);
int cb_store_write(uint8_t object, const void *data, uint32_t length);
void cb_kid_session_defaults(cb_kid_session_t *);
cb_result_t cb_kid_session_encode(const cb_kid_session_t *, uint8_t *, uint32_t);
cb_result_t cb_kid_session_decode(cb_kid_session_t *, const uint8_t *, uint32_t);
cb_result_t cb_kid_session_load(cb_kid_session_t *);       /* defaults unless OK */
cb_result_t cb_kid_session_save(const cb_kid_session_t *);
/* Scheduler: a long/unreliable service gap restarts the quiet interval. */
typedef struct { uint32_t edit, audio, service, write; uint8_t started, wrote; } cb_save_clock_t;
uint8_t cb_save_due(cb_save_clock_t *, uint32_t now, uint8_t dirty, uint8_t quiet, uint8_t guarded);
#endif
