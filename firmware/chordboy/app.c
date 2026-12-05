/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
/* Kidboy, the application (docs/KID-MODE.md §5-§8). Composition (firmware.c):
 * after input.c, output.c, kid_store.c, kid_songs.c and speech.c; sound.c and
 * kid_drums.c follow. Everything except cb_app_service() and cb_app_screen()
 * runs at the audio control boundary. Musical output goes through
 * cb_output_sink() panel owners, so MIDI Out, ownership and PANIC are shared
 * by songs, letters, numbers, piano keys and MIDI in. Drums and speech are
 * local only. */
#include "app.h"
#include "identity.h"
#include "kid.h"
#include "kid_drums.h"
#include "kid_songs.h"
#include "kid_store.h"
#include "output.h"
#include "platform.h"
#include "speech.h"
#define CB_KID_NONE 255u
#define CB_KID_SPLASH_MS 1200u
const cb_kid_sound_t cb_kid_sounds[CB_KID_SOUNDS] = {
    {4, 0, 3, "PIANO"}, {12, 1, 3, "MUSIC BOX"}, {12, 5, 3, "MARIMBA"}, {7, 0, 3, "ORGAN"},
    {4, 2, 3, "FLUTE"}, {3, 2, 3, "ROBOT"}, {5, 0, 2, "CHOIR"}, {9, 4, 2, "KALIMBA"},
    {0, 11, 3, "STRINGS"}, {4, 3, 3, "SAX"},
    /* Task 2540: classic keys and pads, appended so saved indices keep their sound. */
    {12, 0, 3, "EL PIANO"}, {0, 5, 3, "SOFT KEYS"}, {7, 1, 3, "JAZZ ORGAN"}, {9, 8, 2, "HARP"},
    {0, 1, 3, "SOFT PAD"}, {12, 4, 3, "DREAM PAD"}, {8, 0, 2, "CLOUD PAD"}
};
/* Each card has its own button kit (Felucca DRUM presets 0..3). */
const uint8_t cb_kid_card_kit[CB_KID_CARDS] = {0, 3, 2, 1}; /* DRUM, PERC, TIGHT, DEEP */
static cb_screen_t cb_snapshot;
static uint32_t cb_audio_seen;
static volatile uint8_t cb_flash_busy;
static uint8_t cb_backup_busy;
static struct {
    cb_kid_song_player_t player;
    uint32_t pads, buttons, piano, now, blip_at, dot_at, splash_at, toast_at;
    uint16_t blip_ms, splash_ms;
    uint8_t card, sound, speed, key, letter, color, dots_total, dots_lit, beat;
    uint8_t blip, splash, toast;
    char glyph[3];
} cb_kid;
/* Session: the control context owns cb_session; the main loop saves a copy. */
static cb_kid_session_t cb_session, cb_restored_session;
static uint8_t cb_session_dirty, cb_session_restore;
static cb_save_clock_t cb_autosave;

static void cb_text_copy(char *d, const char *s, uint32_t n)
{
    uint32_t i = 0;
    while (i + 1 < n && s[i]) {
        d[i] = s[i];
        i++;
    }
    d[i] = 0;
}
static int32_t cb_limit(int32_t n, int32_t lo, int32_t hi) { return n < lo ? lo : n > hi ? hi : n; }
static uint8_t cb_wrap(int32_t n, uint8_t count)
{
    n %= count;
    return (uint8_t)(n < 0 ? n + count : n);
}
static void cb_kid_note(uint8_t on, cb_owner_t owner, uint8_t pitch, uint8_t velocity)
{
    cb_note_sink_t s = cb_output_sink();
    if (on) s.on(s.context, owner, pitch, velocity, 1);
    else s.off(s.context, owner, pitch);
}
static void cb_kid_blip_off(void)
{
    if (cb_kid.blip != CB_KID_NONE) cb_kid_note(0, CB_KID_OWNER_BLIP, cb_kid.blip, 0);
    cb_kid.blip = CB_KID_NONE;
}
static void cb_kid_blip(uint8_t pitch, uint8_t velocity, uint16_t ms)
{
    cb_kid_blip_off();
    cb_kid_note(1, CB_KID_OWNER_BLIP, pitch, velocity);
    cb_kid.blip = pitch; cb_kid.blip_at = cb_kid.now; cb_kid.blip_ms = ms;
}
/* Letter i sounds C-major degree (i mod 15) from C4: A C4, B D4 ... O C6, P C4. */
static uint8_t cb_kid_letter_pitch(uint8_t i)
{
    static const uint8_t major[7] = {0, 2, 4, 5, 7, 9, 11};
    i = (uint8_t)(i % 15u);
    return (uint8_t)(60u + major[i % 7u] + 12u * (i / 7u));
}
static void cb_kid_glyph(uint8_t a, uint8_t b, uint8_t color)
{
    cb_kid.glyph[0] = (char)a; cb_kid.glyph[1] = (char)b; cb_kid.glyph[2] = 0; cb_kid.color = color;
}
static void cb_kid_letter(uint8_t i)
{
    cb_kid.letter = i;
    cb_kid_glyph((uint8_t)('A' + i), 0, (uint8_t)(cb_kid_letter_pitch(i) % 12u));
}
static void cb_kid_number(uint8_t n)
{
    if (n > 9) cb_kid_glyph((uint8_t)('0' + n / 10u), (uint8_t)('0' + n % 10u), CB_KID_GLYPH_NONE);
    else cb_kid_glyph((uint8_t)('0' + n), 0, CB_KID_GLYPH_NONE);
}
static void cb_kid_clear(void)
{
    cb_kid.glyph[0] = 0; cb_kid.color = CB_KID_GLYPH_NONE;
    cb_kid.letter = cb_kid.key = CB_KID_NONE; cb_kid.dots_total = cb_kid.dots_lit = 0;
}
/* Stop everything: PANIC drops every claim (song, blips, piano keys, MIDI-in
 * notes), every drum voice and the speech clip; the player forgets its notes
 * (output already released them) and stops silently. */
static void cb_app_panic(void)
{
    cb_output_panic();
    cb_kid_song_forget(&cb_kid.player);
    cb_kid_song_stop(&cb_kid.player);
    cb_kid.blip = CB_KID_NONE; cb_kid.piano = 0;
    cb_kid.dots_total = cb_kid.dots_lit;
    cb_speech_stop();
}
static void cb_kid_say(void *c, uint8_t clip) { (void)c; cb_speech_play(clip); }
static void cb_kid_show(void *c, uint8_t v)
{
    (void)c;
    if (v >= 'A' && v <= 'Z') cb_kid_letter((uint8_t)(v - 'A'));
    else if (v < 26u) { cb_kid_number(v); cb_kid.dots_total = cb_kid.dots_lit = v; }
}
static void cb_kid_beat(void *c, uint8_t b) { (void)c; (void)b; cb_kid.beat++; }
static void cb_kid_done(void *c, uint8_t song, uint8_t cheer)
{
    (void)c; (void)song;
    if (cheer) cb_speech_play(CB_SPEECH_CHEER);
}
/* Felucca's factory loader and crossfade; notes are deferred while it runs,
 * so a playing song continues on the new sound without a panic. */
static void cb_kid_sound(void)
{
    cb_platform_sound(cb_kid_sounds[cb_kid.sound].engine, cb_kid_sounds[cb_kid.sound].preset);
    cb_kid_song_set_harmony(&cb_kid.player, cb_kid_sounds[cb_kid.sound].harmony);
}
static void cb_kid_session_edit(uint32_t ms)
{
    cb_session.card = cb_kid.card; cb_session.sound = cb_kid.sound; cb_session.speed = cb_kid.speed;
    cb_session_dirty = 1; cb_autosave.edit = ms;
}
static void cb_kid_card_splash(uint32_t ms, uint16_t splash_ms)
{
    cb_kid.splash = 1; cb_kid.splash_ms = splash_ms; cb_kid.splash_at = ms;
}
static void cb_kid_apply(const cb_kid_session_t *s, uint32_t ms, uint16_t splash_ms)
{
    cb_app_panic();
    cb_kid.card = s->card < CB_KID_CARDS ? s->card : CB_KID_SONGS;
    cb_kid.sound = s->sound < CB_KID_SOUNDS ? s->sound : 0;
    cb_kid.speed = (uint8_t)cb_limit(s->speed, CB_KID_SPEED_MIN, CB_KID_SPEED_MAX);
    cb_kid_song_set_speed(&cb_kid.player, cb_kid.speed);
    cb_kid_clear();
    cb_kid_sound();
    cb_platform_drum_kit(cb_kid_card_kit[cb_kid.card]);
    cb_kid_card_splash(ms, splash_ms);
}
void cb_app_init(void)
{
    static const cb_kid_song_hooks_t hooks = {0, cb_kid_say, cb_kid_show, cb_kid_beat, cb_kid_done};
    cb_note_sink_t sink = cb_output_sink();
    cb_input_reset();
    memset(&cb_kid, 0, sizeof cb_kid);
    cb_kid.blip = CB_KID_NONE;
    cb_session_dirty = cb_session_restore = 0;
    cb_autosave = (cb_save_clock_t){0};
    cb_audio_seen = cb_platform_audio_revision();
    cb_backup_busy = cb_flash_busy = 0;
    cb_kid_song_init(&cb_kid.player, &sink, &hooks, CB_KID_OWNER_SONG, 3);
    cb_kid_session_load(&cb_session);
    cb_platform_drum_enable(1);
    cb_snapshot = (cb_screen_t){0};
    /* After the 1.2 s boot splash, the restored card's splash shows for 1.2 s. */
    cb_kid_apply(&cb_session, 0, 2u * CB_KID_SPLASH_MS);
    cb_text_copy(cb_snapshot.message, cb_speech_ready() ? CHORDBOY_VERSION : cb_speech_status(), sizeof cb_snapshot.message);
    cb_app_control(0, 0); /* Publish the first snapshot before the first draw. */
}
static void cb_kid_song(uint8_t song)
{
    if (cb_kid.player.playing && cb_kid.player.song == song) { cb_kid_song_stop(&cb_kid.player); return; }
    cb_kid_blip_off();
    cb_speech_stop();
    if (cb_kid.card != CB_KID_SONGS) cb_kid_clear();
    cb_kid_song_start(&cb_kid.player, song);
}
static void cb_kid_press(uint8_t pad)
{
    uint8_t card = cb_kid.card;
    cb_kid.splash = 0;
    if (card == CB_KID_SONGS || (pad == CB_PAD_COUNT - 1u && card != CB_KID_PIANO)) {
        cb_kid_song(card == CB_KID_SONGS ? pad : card == CB_KID_LETTERS ? CB_KID_SONG_ABC : CB_KID_SONG_COUNT10);
        cb_kid.key = pad;
        return;
    }
    if (cb_kid.player.playing) cb_kid_song_stop(&cb_kid.player);
    cb_kid.key = pad;
    if (card == CB_KID_LETTERS) {
        cb_kid_letter(pad);
        cb_kid_blip(cb_kid_letter_pitch(pad), 80, 500);
        cb_speech_play((uint8_t)(CB_SPEECH_A + pad));
    } else if (card == CB_KID_NUMBERS) {
        cb_kid_blip_off();
        cb_kid_number(pad);
        cb_kid.dots_total = pad; cb_kid.dots_lit = 0; cb_kid.dot_at = cb_kid.now;
        cb_speech_play((uint8_t)(pad <= 10u ? CB_SPEECH_N0 + pad : CB_SPEECH_N11 + pad - 11u));
    } else {
        static const char names[] = "CCDDEFFGGAAB";
        uint8_t pitch = (uint8_t)(CB_PAD_ROOT + pad), pc = (uint8_t)(pitch % 12u);
        cb_kid_glyph((uint8_t)names[pc], (0x54Au >> pc) & 1u ? '#' : 0, pc);
        cb_kid.piano |= 1u << pad;
        cb_kid_note(1, (cb_owner_t)(pad + 1u), pitch, 100);
    }
}
uint8_t cb_kid_event(const cb_event_t *e, uint32_t ms)
{
    uint32_t bit = 1u << (e->id & 31u);
    cb_kid.now = ms;
    if (e->kind == CB_EV_PANIC) {
        cb_kid.buttons = cb_buttons; cb_kid.pads = cb_pads; /* recover dropped releases */
        cb_app_panic();
    } else if (e->kind == CB_EV_PAD_DOWN && e->id < CB_PAD_COUNT) {
        cb_kid.pads |= bit;
        cb_kid_press(e->id);
    } else if (e->kind == CB_EV_PAD_UP && e->id < CB_PAD_COUNT) {
        cb_kid.pads &= ~bit;
        if (cb_kid.piano & bit) {
            cb_kid.piano &= ~bit;
            cb_kid_note(0, (cb_owner_t)(e->id + 1u), (uint8_t)(CB_PAD_ROOT + e->id), 0);
        }
    } else if (e->kind == CB_EV_BUTTON_DOWN && e->id < CB_BUTTON_COUNT) {
        cb_kid.buttons |= bit;
        if (cb_kid_drum_note[e->id]) cb_platform_drum(cb_kid_drum_note[e->id], cb_kid_drum_velocity[e->id]);
        else cb_app_panic(); /* OCT- / OCT+: stop everything */
    } else if (e->kind == CB_EV_BUTTON_UP && e->id < CB_BUTTON_COUNT) {
        cb_kid.buttons &= ~bit;
    } else if (e->kind == CB_EV_ENCODER && e->delta) {
        if (e->id == CB_ENC_PRESETS) {
            cb_app_panic();
            cb_kid.card = cb_wrap((int32_t)cb_kid.card + e->delta, CB_KID_CARDS);
            cb_platform_drum_kit(cb_kid_card_kit[cb_kid.card]);
            cb_kid_clear();
            cb_kid_card_splash(ms, CB_KID_SPLASH_MS);
            cb_kid_session_edit(ms);
        } else if (e->id == CB_ENC_SELECT) {
            cb_kid.sound = cb_wrap((int32_t)cb_kid.sound + e->delta, CB_KID_SOUNDS);
            cb_kid_sound();
            cb_kid_session_edit(ms);
        } else if (e->id == CB_ENC_K1) {
            cb_kid.speed = (uint8_t)cb_limit((int32_t)cb_kid.speed + 10 * e->delta,
                                             CB_KID_SPEED_MIN, CB_KID_SPEED_MAX);
            cb_kid_song_set_speed(&cb_kid.player, cb_kid.speed);
            cb_kid.toast = 1; cb_kid.toast_at = ms;
            cb_kid_session_edit(ms);
        }
    }
    return 1; /* TAP, HOLD and the other knobs do nothing; there is no page to reach */
}
void cb_kid_snapshot(cb_kid_screen_t *k)
{
    memset(k, 0, sizeof *k);
    k->card = cb_kid.card; k->card_splash = cb_kid.splash; k->sound = cb_kid.sound;
    k->playing = cb_kid.player.playing; k->key = cb_kid.key;
    memcpy(k->glyph, cb_kid.glyph, sizeof k->glyph);
    k->glyph_color = cb_kid.color; k->dots_total = cb_kid.dots_total; k->dots_lit = cb_kid.dots_lit;
    k->letter = cb_kid.letter; k->beat = cb_kid.beat;
    k->speed = (uint8_t)(cb_kid.speed / 10u); k->speed_toast = cb_kid.toast; k->voice_ok = cb_speech_ready();
    k->piano_keys = cb_kid.piano;
    if (cb_kid.player.playing && cb_kid.player.song < CB_KID_SONG_RECORDS) {
        k->progress = cb_kid_song_progress(&cb_kid.player);
        cb_text_copy(k->title, cb_kid_song_titles[cb_kid.player.song], sizeof k->title);
    }
    cb_text_copy(k->sound_name, cb_kid_sounds[cb_kid.sound].name, sizeof k->sound_name);
}
void cb_app_control(uint32_t frames, uint32_t ms)
{
    static const uint8_t dot_note[5] = {60, 62, 64, 65, 67};
    cb_event_t e;
    cb_kid.now = ms;
    if (cb_session_restore) {
        cb_session_restore = 0;
        cb_session = cb_restored_session;
        cb_kid_apply(&cb_session, ms, CB_KID_SPLASH_MS);
        cb_text_copy(cb_snapshot.message, "RESTORED", sizeof cb_snapshot.message);
        cb_snapshot.notice_id++;
    }
    cb_input_tick(ms, 400);
    while (cb_input_take(&e)) cb_kid_event(&e, ms);
    cb_kid_song_advance(&cb_kid.player, frames);
    if (cb_kid.blip != CB_KID_NONE && ms - cb_kid.blip_at >= cb_kid.blip_ms) cb_kid_blip_off();
    /* Dot counting follows K1 like the songs (task 2540): 400 + 150 ms per dot at 100 %. */
    while (cb_kid.dots_lit < cb_kid.dots_total &&
           ms - cb_kid.dot_at >= (400u + 150u * cb_kid.dots_lit) * 100u / cb_kid.speed) {
        uint8_t i = cb_kid.dots_lit++;
        cb_kid_blip(dot_note[i % 5u], cb_kid.dots_lit == cb_kid.dots_total ? 120 : 90, 140);
    }
    if (cb_kid.splash && ms - cb_kid.splash_at >= cb_kid.splash_ms) cb_kid.splash = 0;
    if (cb_kid.toast && ms - cb_kid.toast_at >= 1500u) cb_kid.toast = 0;
    if (!cb_kid.player.playing) cb_kid.beat = ms % 3200u >= 3060u; /* idle blink */
    cb_kid_snapshot(&cb_snapshot.kid);
    cb_output_pitches(cb_snapshot.owned_pitch_bits);
    cb_snapshot.held_pads = cb_kid.pads;
    cb_snapshot.active = cb_kid.player.playing || cb_kid.piano || cb_kid.blip != CB_KID_NONE;
    cb_snapshot.revision++;
}
void cb_app_service(uint32_t ms)
{
    cb_kid_session_t session;
    uint8_t due, quiet = cb_platform_quiet(), guard;
    uint32_t f = cb_platform_lock();
    uint32_t audio_revision = cb_platform_audio_revision();
    if (audio_revision != cb_audio_seen) quiet = 0;
    cb_audio_seen = audio_revision;
    guard = !!(cb_backup_busy || cb_session_restore || cb_kid.pads || cb_kid.buttons ||
               cb_kid.player.playing || cb_qw != cb_qr || cb_overflow);
    due = cb_save_due(&cb_autosave, ms, cb_session_dirty, quiet, guard);
    session = cb_session;
    cb_platform_unlock(f);
    if (due) {
        cb_result_t r = cb_kid_session_save(&session);
        f = cb_platform_lock();
        cb_autosave.wrote = 1; cb_autosave.write = ms;
        if (r == CB_OK && !memcmp(&session, &cb_session, sizeof session)) cb_session_dirty = 0;
        cb_platform_unlock(f);
    }
}
void cb_app_screen(cb_screen_t *s)
{
    uint32_t f = cb_platform_lock();
    *s = cb_snapshot;
    cb_platform_unlock(f);
}
/* Power-on calibration: both raw OCT buttons must stay down 3 s (with a
 * countdown on the boot screen); a shorter hold boots normally. */
uint8_t cb_kid_calibration(uint8_t both, uint32_t held_ms)
{
    if (!both) return 0;
    return held_ms < 3000u ? 1 : 2;
}
