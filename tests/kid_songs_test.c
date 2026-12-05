/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../firmware/chordboy/kid_songs.h"
#include "../firmware/chordboy/types.h"

typedef struct { uint32_t frame; uint8_t on, owner, note; } event_t;
static struct {
    uint8_t active[4][128], says[64], shows[64];
    unsigned nsay, nshow, nbeat, ndone, cheer, song, ons, offs, count;
    uint32_t frame, beat0;
    event_t events[8192];
} logbook;
static void note_on(void *ctx, cb_owner_t owner, uint8_t note, uint8_t vel, uint8_t retrigger)
{
    unsigned v = owner - 24u, i;
    (void)ctx;
    assert(v < 4 && note < 128 && retrigger == 1);
    assert(vel == (v ? 64 : 100));
    assert(note >= (v ? 48 : 55) && note <= (v ? 82 : 84));
    for (i = 0; i < 128; ++i) assert(!logbook.active[v][i]);
    logbook.active[v][note] = 1;
    ++logbook.ons;
    assert(logbook.count < 8192);
    logbook.events[logbook.count++] = (event_t){logbook.frame, 1, (uint8_t)v, note};
}
static void note_off(void *ctx, cb_owner_t owner, uint8_t note)
{
    unsigned v = owner - 24u;
    (void)ctx;
    assert(v < 4 && logbook.active[v][note]);
    logbook.active[v][note] = 0;
    ++logbook.offs;
    assert(logbook.count < 8192);
    logbook.events[logbook.count++] = (event_t){logbook.frame, 0, (uint8_t)v, note};
}
static void say(void *ctx, uint8_t n) { (void)ctx; assert(logbook.nsay < 64); logbook.says[logbook.nsay++] = n; }
static void show(void *ctx, uint8_t n) { (void)ctx; assert(logbook.nshow < 64); logbook.shows[logbook.nshow++] = n; }
static void beat(void *ctx, uint8_t n)
{
    (void)ctx;
    assert(n < 4);
    if (!logbook.nbeat) { assert(n == 0); logbook.beat0 = logbook.frame; }
    ++logbook.nbeat;
}
static void done(void *ctx, uint8_t n, uint8_t cheer)
{
    unsigned v, k;
    (void)ctx;
    for (v = 0; v < 4; ++v) for (k = 0; k < 128; ++k) assert(!logbook.active[v][k]);
    ++logbook.ndone;
    logbook.cheer = cheer;
    logbook.song = n;
}
static cb_kid_song_player_t player;
static void init(unsigned harmony)
{
    cb_note_sink_t sink = {0, note_on, note_off};
    cb_kid_song_hooks_t hooks = {0, say, show, beat, done};
    memset(&logbook, 0, sizeof logbook);
    cb_kid_song_init(&player, &sink, &hooks, 24, (uint8_t)harmony);
}
static void step(uint32_t frames)
{
    logbook.frame += frames;
    cb_kid_song_advance(&player, frames);
}
static unsigned at(uint32_t frame, unsigned owner, unsigned on, unsigned note)
{
    unsigned i, n = 0;
    for (i = 0; i < logbook.count; ++i) {
        event_t *e = &logbook.events[i];
        if (e->frame == frame && e->owner == owner && e->on == on && e->note == note) ++n;
    }
    return n;
}
static void twinkle_timing(void)
{
    unsigned speeds[] = {50, 100, 150}, j;
    for (j = 0; j < 3; ++j) {
        uint32_t tick = 220500u / speeds[j], i;
        init(3);
        cb_kid_song_set_speed(&player, (uint8_t)speeds[j]);
        assert(cb_kid_song_start(&player, 0) == CB_OK);
        assert(at(0, 0, 1, 60) && at(0, 1, 1, 48) && at(0, 2, 1, 52) && at(0, 3, 1, 55));
        for (i = 0; i < 49u * tick; ++i) step(1);
        assert(at(11u*tick, 0, 0, 60));
        assert(at(12u*tick, 0, 1, 60));
        assert(at(23u*tick, 0, 0, 60));
        assert(at(24u*tick, 0, 1, 67));
        assert(at(35u*tick, 0, 0, 67));
        assert(at(36u*tick, 0, 1, 67));
        assert(at(47u*tick, 1, 0, 48));
        assert(at(48u*tick, 1, 1, 53)); /* new F, one downbeat strike */
        cb_kid_song_stop(&player);
        assert(logbook.ons == logbook.offs && !logbook.ndone);
    }
    /* Same chord at a downbeat still re-strikes; G at the half-bar gets a gap. */
    init(3); assert(cb_kid_song_start(&player, 4) == CB_OK);
    while (player.elapsed < 49) step(1);
    assert(at((47u*22050000u+11199u)/11200u, 1, 0, 48));
    assert(at((48u*22050000u+11199u)/11200u, 1, 1, 48));
    cb_kid_song_stop(&player);
    /* Half-bar C -> G (COUNT TO 25 bar 1, 100 BPM; Hot Cross Buns until task 2540). */
    init(3); assert(cb_kid_song_start(&player, CB_KID_SONG_COUNT10) == CB_OK);
    while (player.elapsed < 25) step(1);
    assert(at((23u*22050000u+9999u)/10000u, 1, 0, 48));
    assert(at((24u*22050000u+9999u)/10000u, 1, 1, 55));
    cb_kid_song_stop(&player);
}
static void pickup_timing(void)
{
    unsigned i;
    init(3); assert(cb_kid_song_start(&player, 6) == CB_OK);
    assert(!logbook.nbeat && player.harmony.count == 0);
    for (i = 0; i < 26460; ++i) step(1);
    assert(logbook.nbeat == 1 && logbook.beat0 == 26460);
    assert(at(26460, 0, 1, 69) && at(26460, 1, 1, 48));
    cb_kid_song_stop(&player);
    init(3); assert(cb_kid_song_start(&player, 7) == CB_OK);
    assert(logbook.nbeat == 1);
    while (player.elapsed < 17) step(1);
    assert(logbook.nbeat == 1);
    while (player.elapsed < 18) step(1);
    assert(logbook.nbeat == 2); /* compound beats are dotted quarters */
    cb_kid_song_stop(&player);
}
static void all_songs(void)
{
    unsigned song, max, i;
    for (song = 0; song < CB_KID_SONG_RECORDS; ++song) for (max = 0; max <= 3; ++max) {
        uint8_t previous = 0;
        init(max); assert(cb_kid_song_start(&player, (uint8_t)song) == CB_OK);
        assert(!cb_kid_song_progress(&player));
        while (player.playing) {
            step(137);
            assert(player.harmony.count <= max);
            assert(cb_kid_song_progress(&player) >= previous);
            previous = cb_kid_song_progress(&player);
        }
        assert(previous == 255 && logbook.ndone == 1 && logbook.song == song);
        assert(logbook.cheer == (song >= 27));
        assert(logbook.ons == logbook.offs);
        step(0xffffffffu); assert(logbook.ndone == 1);
        cb_kid_song_stop(&player); assert(logbook.ons == logbook.offs);
        if (song == CB_KID_SONG_ABC) {
            assert(!logbook.nsay && logbook.nshow == 26);
            for (i = 0; i < 26; ++i) assert(logbook.shows[i] == 65+i);
        } else if (song == CB_KID_SONG_COUNT10) {
            /* COUNT TO 25 (task 2540): 0..10 from the bank (26..36), 11..25 built in (38..52). */
            assert(logbook.nsay == 26 && logbook.nshow == 26);
            for (i = 0; i < 26; ++i) assert(logbook.says[i] == (i <= 10 ? 26+i : 38+i-11) && logbook.shows[i] == i);
        }
        /* Stops at all kinds of boundaries, rests and active note gates. */
        for (i = 0; i < 100; ++i) {
            init(max); assert(cb_kid_song_start(&player, (uint8_t)song) == CB_OK);
            step(i*4321u); cb_kid_song_stop(&player);
            assert(logbook.ons == logbook.offs && !player.playing);
        }
    }
}
static void controls_and_overflow(void)
{
    uint32_t n;
    init(3); assert(cb_kid_song_start(&player, 0) == CB_OK);
    assert(cb_kid_song_start(&player, 255) == CB_INVALID && player.song == 0 && player.playing);
    step(1234); n = logbook.count;
    cb_kid_song_set_harmony(&player, 0); assert(player.harmony.count == 3 && logbook.count == n);
    while (player.elapsed < 48) step(64);
    assert(!player.harmony.count);
    cb_kid_song_set_harmony(&player, 255); assert(player.max_harmony == 3);
    while (player.elapsed < 72) step(64);
    assert(player.harmony.count == 3);
    /* A real PANIC has already released these externally: forget must not
     * manufacture unmatched offs and must retain cursor/clock/playing. */
    n = logbook.count;
    memset(logbook.active, 0, sizeof logbook.active);
    logbook.offs = logbook.ons;
    cb_kid_song_forget(&player); assert(player.playing && logbook.count == n);
    step(100000); assert(logbook.count > n);
    cb_kid_song_stop(&player); assert(logbook.ons == logbook.offs);
    assert(cb_kid_song_start(&player, 0) == CB_OK);
    step(12345); assert(cb_kid_song_start(&player, 2) == CB_OK);
    cb_kid_song_stop(&player); assert(logbook.ons == logbook.offs);
    cb_kid_song_set_speed(&player, 0); assert(player.speed == 50);
    cb_kid_song_set_speed(&player, 255); assert(player.speed == 150);
    init(3); cb_kid_song_set_speed(&player, 150);
    assert(cb_kid_song_start(&player, 11) == CB_OK); /* 132 BPM */
    step(0xffffffffu); assert(!player.playing && logbook.ndone == 1 && logbook.ons == logbook.offs);
    /* Accumulating one-frame chunks and a huge call must produce identical
     * musical event order, including the final release (no frame clock). */
    init(0); cb_kid_song_init(&player, 0, 0, 24, 0);
    assert(cb_kid_song_start(&player, 0) == CB_OK);
    cb_kid_song_advance(&player, 0xffffffffu); assert(!player.playing);
}
static void block_invariance(void)
{
    event_t reference[8192];
    uint32_t seed = 0xfffffff0u;
    unsigned count, i;
    init(3); cb_kid_song_set_speed(&player, 150);
    assert(cb_kid_song_start(&player, 11) == CB_OK);
    cb_kid_song_advance(&player, 0xffffffffu);
    count = logbook.count;
    memcpy(reference, logbook.events, count * sizeof(*reference));
    init(3); cb_kid_song_set_speed(&player, 150);
    assert(cb_kid_song_start(&player, 11) == CB_OK);
    while (player.playing) {
        seed = seed * 1664525u + 1013904223u; /* deliberate unsigned wrap */
        cb_kid_song_advance(&player, seed % 8191u + 1u);
    }
    assert(logbook.count == count);
    for (i = 0; i < count; ++i) {
        assert(reference[i].on == logbook.events[i].on);
        assert(reference[i].owner == logbook.events[i].owner);
        assert(reference[i].note == logbook.events[i].note);
    }
    assert(logbook.ons == logbook.offs && logbook.ndone == 1);
}
int main(void)
{
    twinkle_timing(); pickup_timing(); all_songs(); controls_and_overflow(); block_invariance();
    printf("Kid songs PASS: all 29, exact frame timing, pickups, speed, owners, stop/forget, hooks, UINT32_MAX; player %zu B on host\n", sizeof player);
    return 0;
}
