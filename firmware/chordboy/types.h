/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#ifndef CHORDBOY_TYPES_H
#define CHORDBOY_TYPES_H
#include <stdint.h>
#define CB_PAD_COUNT 27u
#define CB_PAD_ROOT 53u /* pad 0 = F3; pad 26 = G5 */
#define CB_MAX_NOTES 8u
#define CB_NO_PAD 255u
typedef enum { CB_OK, CB_INVALID, CB_UNAVAILABLE, CB_BUSY, CB_IO_ERROR } cb_result_t;
/* Ownership is independent of pitch. 0 is invalid, panel owners are 1..27.
 * USB: 0x100 + channel*128 + note; TRS: 0x900 + channel*128 + note.
 * A sink is copied, not retained by address. Its context must outlive the user. */
typedef uint16_t cb_owner_t;
typedef struct {
    void *context;
    void (*on)(void *, cb_owner_t, uint8_t note, uint8_t velocity, uint8_t retrigger);
    void (*off)(void *, cb_owner_t, uint8_t note);
} cb_note_sink_t;
/* Song accompaniment chord quality bits (banks/songs.json chord symbols). */
enum { CB_MOD_MINOR=1u, CB_MOD_DOM7=2u, CB_MOD_MAJ7=4u, CB_MOD_NINTH=8u };
typedef struct { uint8_t count, note[CB_MAX_NOTES]; } cb_notes_t;
#endif
