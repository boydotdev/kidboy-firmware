/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#include "kid_songs.h"
#include "kid_songs_data.h"

/* acc units are frames*bpm*percent. Dividing 44100*60*100 by 12
 * first preserves fractional ticks at every block size, with 32-bit math. */
#define CB_KID_TICK_ACC 22050000u
typedef char cb_kid_player_size_guard[(sizeof(cb_kid_song_player_t) <= 96) ? 1 : -1];
typedef char cb_kid_record_size_guard[(sizeof(cb_kid_song_t) == 8) ? 1 : -1];

static void cb_kid_melody_off(cb_kid_song_player_t *p)
{
    if (p->melody != 255 && p->sink.off)
        p->sink.off(p->sink.context, p->owner_base, p->melody);
    p->melody = 255;
}
static void cb_kid_harmony_off(cb_kid_song_player_t *p)
{
    uint8_t i;
    for (i = 0; i < p->harmony.count; ++i)
        if (p->sink.off)
            p->sink.off(p->sink.context, (cb_owner_t)(p->owner_base + 1u + i), p->harmony.note[i]);
    p->harmony.count = 0;
}
/* Close root-position voicing of a CB_MOD_* quality, sorted and unique: the
 * song accompaniment needs nothing else (no inversions, spreads or banks). */
static const uint8_t cb_kid_quality[16][6] = {
    {3,0,4,7}, {3,0,3,7}, {4,0,4,7,10}, {4,0,3,7,10},
    {4,0,4,7,11}, {4,0,3,7,11}, {3,0,5,7}, {4,0,3,6,10},
    {4,0,4,7,14}, {4,0,3,7,14}, {5,0,4,7,10,14}, {5,0,3,7,10,14},
    {5,0,4,7,11,14}, {5,0,3,7,11,14}, {5,0,5,7,10,14}, {4,0,3,6,9}
};
static void cb_kid_chord_strike(cb_kid_song_player_t *p)
{
    const uint8_t *q;
    uint8_t i;
    cb_kid_harmony_off(p);
    if (p->chord_root == 255 || !p->max_harmony)
        return;
    q = cb_kid_quality[p->chord_mods & 15u];
    p->harmony.count = q[0] < p->max_harmony ? q[0] : p->max_harmony;
    for (i = 0; i < p->harmony.count; ++i)
        p->harmony.note[i] = (uint8_t)(48u + p->chord_root + q[1u + i]);
    for (i = 0; i < p->harmony.count; ++i)
        if (p->sink.on)
            p->sink.on(p->sink.context, (cb_owner_t)(p->owner_base + 1u + i), p->harmony.note[i], 64, 1);
}
void cb_kid_song_forget(cb_kid_song_player_t *p)
{
    p->melody = 255;
    p->harmony.count = 0;
}
void cb_kid_song_stop(cb_kid_song_player_t *p)
{
    cb_kid_melody_off(p);
    cb_kid_harmony_off(p);
    p->playing = 0;
    p->acc = 0;
}
void cb_kid_song_set_speed(cb_kid_song_player_t *p, uint8_t percent)
{
    p->speed = percent < 50 ? 50 : percent > 150 ? 150 : percent;
}
void cb_kid_song_set_harmony(cb_kid_song_player_t *p, uint8_t max)
{
    p->max_harmony = max > 3 ? 3 : max;
}
void cb_kid_song_init(cb_kid_song_player_t *p, const cb_note_sink_t *sink,
                      const cb_kid_song_hooks_t *hooks, cb_owner_t base, uint8_t max)
{
    uint8_t *bytes = (uint8_t *)p;
    uint32_t i;
    for (i = 0; i < sizeof(*p); ++i) bytes[i] = 0;
    if (sink) p->sink = *sink;
    if (hooks) p->hooks = *hooks;
    p->owner_base = base;
    p->speed = 100;
    p->song = 255;
    p->melody = p->chord_root = 255;
    cb_kid_song_set_harmony(p, max);
}
/* Consume zero-time events before the next note/rest. A chord event coincident
 * with a downbeat is one strike, using the NEW chord. */
static uint8_t cb_kid_song_events(cb_kid_song_player_t *p)
{
    const cb_kid_song_t *s = &cb_kid_songs[p->song];
    uint8_t strike = 0;
    while (p->pos < s->length) {
        uint8_t op = cb_kid_song_data[s->offset + p->pos];
        uint8_t arg = cb_kid_song_data[s->offset + p->pos + 1u];
        p->pos += 2;
        if (op <= 0x80) {
            p->wait = arg;
            p->melody_off_at = (uint16_t)(p->elapsed + arg - (arg / 8u ? arg / 8u : 1u));
            if (op < 0x80) {
                p->melody = op;
                if (p->sink.on)
                    p->sink.on(p->sink.context, p->owner_base, op, 100, 1);
                /* The format permits duration 1: its gate is zero ticks. */
                if (p->melody_off_at == p->elapsed) cb_kid_melody_off(p);
            }
            break;
        }
        if (op == 0x81) {
            p->chord_root = arg == 255 ? 255 : arg & 15u;
            p->chord_mods = arg >> 4;
            strike = 1;
        } else if (op == 0x82 && p->hooks.say) {
            p->hooks.say(p->hooks.context, arg);
        } else if (op == 0x83 && p->hooks.show) {
            p->hooks.show(p->hooks.context, arg);
        }
    }
    return strike;
}
/* True if the next tick begins a chord event. Used for the one-tick gap
 * before both half-bar changes and downbeat re-strikes. */
static uint8_t cb_kid_next_chord(const cb_kid_song_player_t *p)
{
    const cb_kid_song_t *s = &cb_kid_songs[p->song];
    uint16_t pos;
    if (p->wait != 1) return 0;
    for (pos = p->pos; pos < s->length; pos += 2) {
        uint8_t op = cb_kid_song_data[s->offset + pos];
        if (op == 0x81) return 1;
        if (op <= 0x80) break;
    }
    return 0;
}
cb_result_t cb_kid_song_start(cb_kid_song_player_t *p, uint8_t song)
{
    const cb_kid_song_t *s;
    uint16_t i;
    if (song >= CB_KID_SONG_RECORDS || !p->owner_base || p->owner_base > 65532u)
        return CB_INVALID;
    cb_kid_song_stop(p);
    s = &cb_kid_songs[song];
    p->song = song;
    p->pos = p->elapsed = p->total = p->wait = 0;
    p->chord_root = 255;
    for (i = 0; i < s->length; i += 2)
        if (cb_kid_song_data[s->offset + i] <= 0x80)
            p->total += cb_kid_song_data[s->offset + i + 1u];
    p->playing = 1;
    cb_kid_song_events(p);
    cb_kid_chord_strike(p);
    if (!s->pickup_ticks && p->hooks.beat) p->hooks.beat(p->hooks.context, 0);
    return CB_OK;
}
static void cb_kid_song_tick(cb_kid_song_player_t *p)
{
    const cb_kid_song_t *s = &cb_kid_songs[p->song];
    uint16_t phase;
    uint8_t strike = 0, downbeat, beat_ticks = s->flags & CB_KID_SONG_COMPOUND ? 18 : 12;
    ++p->elapsed;
    if (p->melody != 255 && p->elapsed == p->melody_off_at) cb_kid_melody_off(p);
    if (p->wait) --p->wait;
    if (!p->wait) strike = cb_kid_song_events(p);
    if (p->elapsed == p->total) {
        cb_kid_song_stop(p);
        if (p->hooks.done) p->hooks.done(p->hooks.context, p->song, !!(s->flags & CB_KID_SONG_CHEER));
        return;
    }
    phase = p->elapsed >= s->pickup_ticks ? (uint16_t)((p->elapsed - s->pickup_ticks) % s->bar_ticks) : 65535u;
    downbeat = phase == 0;
    if (strike || downbeat) cb_kid_chord_strike(p);
    if (phase != 65535u && phase % beat_ticks == 0 && p->hooks.beat)
        p->hooks.beat(p->hooks.context, (uint8_t)(phase / beat_ticks));
    /* First downbeat follows the pickup, not bar_ticks from song start. */
    if ((p->elapsed + 1u >= s->pickup_ticks &&
         (p->elapsed + 1u - s->pickup_ticks) % s->bar_ticks == 0) ||
        cb_kid_next_chord(p) || p->elapsed + 1u == p->total)
        cb_kid_harmony_off(p);
}
void cb_kid_song_advance(cb_kid_song_player_t *p, uint32_t frames)
{
    if (!p->playing) return;
    /* Even UINT32_MAX raw frames are safe. At maximum source tempo/speed,
     * 4096*200*150 + remainder < 146M. No absolute frame clock can wrap. */
    while (frames && p->playing) {
        uint32_t n = frames > 4096u ? 4096u : frames;
        frames -= n;
        p->acc += n * cb_kid_songs[p->song].bpm * p->speed;
        while (p->acc >= CB_KID_TICK_ACC && p->playing) {
            p->acc -= CB_KID_TICK_ACC;
            cb_kid_song_tick(p);
        }
    }
}
uint8_t cb_kid_song_progress(const cb_kid_song_player_t *p)
{
    return p->total ? (uint8_t)((uint32_t)p->elapsed * 255u / p->total) : 0;
}
