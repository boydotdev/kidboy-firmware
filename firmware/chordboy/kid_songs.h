/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#ifndef CHORDBOY_KID_SONGS_H
#define CHORDBOY_KID_SONGS_H
#include "types.h"
#define CB_KID_SONG_PADS 27u
#define CB_KID_SONG_ABC 27u
#define CB_KID_SONG_COUNT10 28u
#define CB_KID_SONG_RECORDS 29u
#define CB_KID_TICKS_PER_QUARTER 12u
#define CB_KID_SONG_CHEER 1u
#define CB_KID_SONG_COMPOUND 2u
typedef struct { uint16_t offset, length; uint8_t bpm, bar_ticks, pickup_ticks, flags; } cb_kid_song_t;
extern const cb_kid_song_t cb_kid_songs[CB_KID_SONG_RECORDS];
extern const uint8_t cb_kid_song_data[];
extern const char cb_kid_song_titles[CB_KID_SONG_RECORDS][24];
typedef struct {
    void *context;
    void (*say)(void *, uint8_t clip);
    void (*show)(void *, uint8_t value);
    void (*beat)(void *, uint8_t beat_in_bar);
    void (*done)(void *, uint8_t song, uint8_t cheer);
} cb_kid_song_hooks_t;
typedef struct {
    cb_note_sink_t sink;
    cb_kid_song_hooks_t hooks;
    cb_owner_t owner_base;
    uint8_t max_harmony, speed, playing, song;
    uint16_t pos, elapsed, total;
    uint32_t acc;
    uint16_t wait, melody_off_at;
    uint8_t melody, chord_root, chord_mods;
    cb_notes_t harmony;
} cb_kid_song_player_t;
/* One control-boundary caller owns the player. Hooks/sink must not re-enter it.
 * owner_base through owner_base+3 must be reserved by the caller (normally 24).
 * Frames are raw 44.1-kHz elapsed frames, independent of MIDI clock transport. */
void cb_kid_song_init(cb_kid_song_player_t *, const cb_note_sink_t *,
                      const cb_kid_song_hooks_t *, cb_owner_t owner_base, uint8_t max_harmony);
cb_result_t cb_kid_song_start(cb_kid_song_player_t *, uint8_t song);
void cb_kid_song_stop(cb_kid_song_player_t *);
void cb_kid_song_forget(cb_kid_song_player_t *);
void cb_kid_song_set_speed(cb_kid_song_player_t *, uint8_t percent);
void cb_kid_song_set_harmony(cb_kid_song_player_t *, uint8_t max);
void cb_kid_song_advance(cb_kid_song_player_t *, uint32_t frames);
uint8_t cb_kid_song_progress(const cb_kid_song_player_t *);
#endif
