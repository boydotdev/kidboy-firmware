/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors
 * Kidboy, the application, on the real host composition: state machine, song
 * player, drum part, speech decoder, factory sound loader, output ownership,
 * the KBS1 session store, the backup object protocol and Felucca DSP. Input
 * goes through the emulator's panel path (calibrated ids, the input layer's
 * taps/holds/PANIC); time is the 44.1 kHz render clock. No device access. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CB_CUSTOM_STORE 1
#define main chordboy_web_main
#include "../web/emu/chordboy_web.c"
#undef main
/* Fake Felucca store: records every object id the firmware asks for. */
static uint8_t kid_record[64];
static int kid_record_len;
static uint32_t store_reads, store_writes, foreign_access, refuse_writes;
int cb_store_read(uint8_t o, void *p, uint32_t n)
{
    store_reads++;
    if (o != CB_STORE_KID) { foreign_access++; return -1; }
    if (kid_record_len <= 0 || n < (uint32_t)kid_record_len) return -1;
    memcpy(p, kid_record, (size_t)kid_record_len);
    return kid_record_len;
}
int cb_store_write(uint8_t o, const void *p, uint32_t n)
{
    if (o != CB_STORE_KID) { foreign_access++; return -1; }
    if (refuse_writes) return -1;
    assert(n <= sizeof kid_record);
    memcpy(kid_record, p, n); kid_record_len = (int)n; store_writes++;
    return 0;
}
/* backup.c (device-only in firmware.c) with a captured SysEx reply. */
static uint8_t sysex_reply[64];
static uint32_t sysex_cmd, sysex_len;
static int ota_send_msg(uint32_t cmd, const uint8_t *body, uint32_t n);
#include "../firmware/chordboy/backup.c"
static int ota_send_msg(uint32_t cmd, const uint8_t *body, uint32_t n)
{
    assert(n <= sizeof sysex_reply);
    sysex_cmd = cmd; sysex_len = n; memcpy(sysex_reply, body, n);
    return 0;
}

static uint32_t pads, buttons;
static void run_ms(uint32_t ms)
{
    uint32_t end = fm1_ms + ms;
    while ((int32_t)(end - fm1_ms) > 0) web_render(64);
}
static void keys(uint32_t m) { pads = m; web_keys(m); run_ms(3); }
static void btns(uint32_t m) { buttons = m; web_buttons(m); run_ms(3); }
static void press(uint8_t pad) { keys(pads | 1u << pad); }
static void lift(uint8_t pad) { keys(pads & ~(1u << pad)); }
static void tap_key(uint8_t pad) { press(pad); lift(pad); }
static void tap_btn(uint8_t b) { btns(buttons | 1u << b); btns(buttons & ~(1u << b)); }
static void turn(uint8_t role, int32_t d) { web_enc(role, d); run_ms(3); }
static uint8_t owned(uint8_t pitch) { return cb_local_count[pitch] != 0; }
static uint32_t owned_count(void) { uint32_t n = 0, i; for (i = 0; i < 128; i++) n += cb_local_count[i] != 0; return n; }
static uint8_t voice_active(void)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++) if (trk[0].v[i].active) return 1;
    return 0;
}
static uint8_t drum_sounding(uint8_t note)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++) if (trk[1].v[i].active && trk[1].v[i].note == note) return 1;
    return 0;
}
static int clip_now(void) /* playing or pending clip, -1 idle */
{
    uint32_t i;
    if (cb_sp.pending != 255) return cb_sp.pending;
    if (!cb_sp.playing) return -1;
    for (i = 0; i <= CB_SPEECH_N25 - CB_SPEECH_N11; i++) /* built-in 11..25 */
        if (cb_sp.data == cb_sp_number_data + cb_sp_numbers[i][0]) return (int)(CB_SPEECH_N11 + i);
    if (!cb_sp.store) return -1;
    for (i = 0; i < cb_sp.clips; i++)
        if (cb_sp.data == cb_sp.store + 4096 + cb_sp_u32(cb_sp.store + 24 + 8 * i)) return (int)i;
    return -2;
}
static uint8_t speech_loaded;
static void load_speech(void)
{
    FILE *f = fopen("assets/speech/speech.cbsp", "rb");
    assert(f);
    memset(host_speech, 255, sizeof host_speech);
    assert(fread(host_speech, 1, sizeof host_speech, f) > 4096);
    fclose(f);
    speech_loaded = 1;
}
static void settle(void) /* shared reverb/delay tails decay below the activity threshold */
{
    uint32_t i;
    for (i = 0; i < 200 && !cb_platform_quiet(); i++) run_ms(100);
}
static void boot_with(uint8_t voice)
{
    host_booted = 0; fm1_ms = 0; pads = buttons = 0;
    memset(&fm1_in, 0, sizeof fm1_in);
    memset(trk, 0, sizeof trk);
    eng_mem_owner[0] = eng_mem_owner[1] = 0;
    store_reads = foreign_access = 0;
    cb_speech_unbind();
    if (voice) assert(web_speech_bind() == CB_OK);
    panel_init();
    cb_sound_init();
    web_boot();
    run_ms(50);
}
static void boot(void) { boot_with(1); }
static void fresh(void) { kid_record_len = 0; boot(); }
static void wait_quiet_save(void)
{
    uint32_t i;
    for (i = 0; i < 100 && cb_session_dirty; i++) run_ms(100);
}
static void set_card(uint8_t card)
{
    turn(CB_ENC_PRESETS, (int32_t)card - (int32_t)cb_kid.card);
    assert(cb_kid.card == card);
    run_ms(1300); /* card splash ends */
}

static void test_sound_table(void)
{
    static const char *const expected[CB_KID_SOUNDS] = {"PIANO", "BELL", "MARIMBA", "FULL ORGAN", "FLUTE",
        "ARP 8BIT", "CHOIR AAH", "KALIMBA", "STRINGS", "SAX", "TINE EP", "SINE KEY", "JAZZ PERC", "HARP",
        "SOFT PAD", "PAD", "CLOUD PAD"};
    static const uint8_t engines[CB_KID_SOUNDS] = {ENGI_SAMPLE, ENGI_FM6, ENGI_FM6, 7, ENGI_SAMPLE, 3, 5,
        ENGI_PHYS, 0, ENGI_SAMPLE, ENGI_FM6, 0, 7, ENGI_PHYS, 0, ENGI_FM6, 8};
    uint32_t i;
    for (i = 0; i < CB_KID_SOUNDS; i++) {
        const engine_t *e = ENGINES[cb_kid_sounds[i].engine];
        assert(cb_kid_sounds[i].engine == engines[i]);
        assert(cb_kid_sounds[i].preset < e->npresets);
        assert(!strcmp(cb_platform_preset_name(cb_kid_sounds[i].engine, cb_kid_sounds[i].preset), expected[i]));
        assert(!e->presets[cb_kid_sounds[i].preset].mono);
        assert(cb_kid_sounds[i].harmony >= 2 && cb_kid_sounds[i].harmony <= 3);
    }
    /* VOICE and PHYS caps: melody + chord stay inside the engine's polyphony. */
    assert(cb_kid_sounds[6].harmony == 2 && cb_kid_sounds[7].harmony == 2);
    /* PHYS (HARP) and GRAIN (CLOUD PAD) play three voices per part. */
    assert(cb_kid_sounds[13].harmony == 2 && cb_kid_sounds[16].harmony == 2);
    for (i = 0; i < CB_KID_SOUNDS; i++) {
        const engine_t *e = ENGINES[cb_kid_sounds[i].engine];
        assert(!e->poly || 1u + cb_kid_sounds[i].harmony <= e->poly);
        assert(cb_kid_sounds[i].name[0] && strlen(cb_kid_sounds[i].name) <= 10);
    }
    assert(cb_platform_sound(ENGI_DIGITAL, 0) == CB_INVALID && cb_platform_sound(NENGINES, 0) == CB_INVALID);
    assert(cb_platform_sound(ENGI_SAMPLE, 250) == CB_INVALID && !cb_platform_preset_name(ENGI_SAMPLE, 250));
    puts("Kidboy sounds: seventeen factory poly presets by name, harmony caps, loader refusals PASS");
}

static void test_record(void)
{
    cb_kid_session_t s = {CB_KID_NUMBERS, 7, 80}, d = {0, 0, 0};
    uint8_t p[CB_KID_RECORD_SIZE], q[CB_KID_RECORD_SIZE];
    uint32_t i;
    assert(cb_kid_session_encode(&s, p, sizeof p) == CB_OK);
    assert(!memcmp(p, "KBS1\x01\0\x10\0\x02\x07\x50\0", 12));
    assert(cb_get32(p + 12) == cb_record_crc(p, 12));
    assert(cb_kid_session_decode(&d, p, sizeof p) == CB_OK && !memcmp(&d, &s, sizeof s));
    assert(cb_kid_session_encode(&s, p, sizeof p - 1) == CB_INVALID);
    assert(cb_kid_session_decode(&d, p, sizeof p - 1) == CB_INVALID);
    for (i = 0; i < CB_KID_RECORD_SIZE; i++) { /* every single-byte corruption is rejected */
        memcpy(q, p, sizeof q); q[i] ^= 0x01;
        assert(cb_kid_session_decode(&d, q, sizeof q) == CB_INVALID);
    }
    {   /* field ranges, even with a correct CRC */
        static const uint8_t bad[][3] = {{4, 0, 100}, {0, CB_KID_SOUNDS, 100}, {0, 0, 40}, {0, 0, 160}, {0, 0, 85}};
        for (i = 0; i < sizeof bad / sizeof bad[0]; i++) {
            memcpy(q, p, sizeof q); memcpy(q + 8, bad[i], 3);
            cb_put32(q + 12, cb_record_crc(q, 12));
            assert(cb_kid_session_decode(&d, q, sizeof q) == CB_INVALID);
            s.card = bad[i][0]; s.sound = bad[i][1]; s.speed = bad[i][2];
            assert(cb_kid_session_encode(&s, q, sizeof q) == CB_INVALID);
        }
        memcpy(q, p, sizeof q); q[4] = 2; cb_put32(q + 12, cb_record_crc(q, 12));
        assert(cb_kid_session_decode(&d, q, sizeof q) == CB_INVALID); /* other versions */
        memcpy(q, p, sizeof q); q[11] = 1; cb_put32(q + 12, cb_record_crc(q, 12));
        assert(cb_kid_session_decode(&d, q, sizeof q) == CB_INVALID); /* reserved byte */
    }
    puts("Kidboy KBS1 record: layout, CRC, every-byte corruption, ranges, version PASS");
}

static void test_boot_and_persistence(void)
{
    cb_kid_session_t s = {CB_KID_PIANO, 3, 70};
    fresh();
    /* Defaults; boot never asks for anything but its own record. */
    assert(!foreign_access && store_reads == 1);
    assert(cb_kid.card == CB_KID_SONGS && cb_kid.sound == 0 && cb_kid.speed == 100);
    assert(trk[0].eng_req == ENGI_SAMPLE && trk[0].preset == 0);
    assert(trk[1].engine == ENGI_DRUM && !trk[1].p[P_MUTE]);
    assert(cb_snapshot.kid.card_splash && !strcmp(cb_snapshot.kid.sound_name, "PIANO"));
    assert(cb_snapshot.kid.voice_ok && !strcmp(cb_snapshot.message, CHORDBOY_VERSION));
    run_ms(2400);
    assert(!cb_snapshot.kid.card_splash); /* boot splash 1.2 s + card splash 1.2 s */
    assert(!store_writes);                /* nothing changed: nothing written */
    /* Card, sound and speed changes save once the toy has been quiet 1.5 s. */
    turn(CB_ENC_PRESETS, 3); turn(CB_ENC_SELECT, 3); turn(CB_ENC_K1, -3);
    assert(cb_session_dirty && !store_writes);
    run_ms(1000);
    assert(!store_writes);
    wait_quiet_save();
    assert(store_writes == 1 && kid_record_len == CB_KID_RECORD_SIZE && !cb_session_dirty);
    {
        cb_kid_session_t d;
        assert(cb_kid_session_decode(&d, kid_record, CB_KID_RECORD_SIZE) == CB_OK && !memcmp(&d, &s, sizeof s));
    }
    /* No save while a song plays or a key is held. */
    set_card(CB_KID_SONGS);
    tap_key(4);
    assert(cb_kid.player.playing && cb_session_dirty);
    run_ms(3000);
    assert(store_writes == 1 && cb_kid.player.playing);
    tap_key(4);
    assert(!cb_kid.player.playing);
    wait_quiet_save();
    assert(store_writes == 2);
    /* A refused write (the store's own quiet guard) keeps the edit pending. */
    refuse_writes = 1; turn(CB_ENC_PRESETS, 3); run_ms(4000);
    assert(cb_session_dirty && store_writes == 2);
    refuse_writes = 0; wait_quiet_save();
    assert(!cb_session_dirty && store_writes == 3);
    /* Power cycle: the record comes back, with its sound loaded on part 0. */
    boot();
    assert(!foreign_access);
    assert(cb_kid.card == CB_KID_PIANO && cb_kid.sound == 3 && cb_kid.speed == 70);
    assert(trk[1].p[P_E0] == DK_DEEP); /* the restored card's button kit */
    assert(trk[0].eng_req == 7 && trk[0].preset == 0 && cb_kid.player.speed == 70);
    assert(cb_snapshot.kid.card == CB_KID_PIANO && cb_snapshot.kid.card_splash);
    /* A corrupt record boots the defaults. */
    kid_record[9] ^= 0x40; boot();
    assert(cb_kid.card == CB_KID_SONGS && cb_kid.sound == 0 && cb_kid.speed == 100);
    /* Without the speech store the toy still works, silently, and says so once. */
    kid_record_len = 0; boot_with(0);
    assert(!cb_snapshot.kid.voice_ok && !strcmp(cb_snapshot.message, "NO VOICE"));
    set_card(CB_KID_LETTERS); tap_key(0);
    assert(cb_snapshot.kid.letter == 0 && clip_now() == -1 && owned(60));
    puts("Kidboy boot/persistence: defaults, own record only, quiet autosave, guards, power cycle, corrupt, no voice PASS");
}

static void test_encoders(void)
{
    uint32_t i;
    uint8_t card;
    fresh(); run_ms(2400);
    /* PRESETS: SONGS -> LETTERS -> NUMBERS -> PIANO, wrapping both ways. */
    for (i = 1; i <= 8; i++) {
        turn(CB_ENC_PRESETS, 1);
        assert(cb_kid.card == i % 4 && cb_snapshot.kid.card_splash);
        assert(trk[1].p[P_E0] == ENGINES[ENGI_DRUM]->presets[cb_kid_card_kit[cb_kid.card]].e[0]);
    }
    /* Every card has its own button kit (task 2540). */
    for (i = 0; i < CB_KID_CARDS; i++) {
        uint32_t j;
        assert(cb_kid_card_kit[i] < CB_KID_DRUM_KITS);
        for (j = 0; j < i; j++) assert(cb_kid_card_kit[i] != cb_kid_card_kit[j]);
    }
    turn(CB_ENC_PRESETS, -1); assert(cb_kid.card == CB_KID_PIANO);
    turn(CB_ENC_PRESETS, 1); assert(cb_kid.card == CB_KID_SONGS);
    run_ms(1250); assert(!cb_snapshot.kid.card_splash);
    /* A card change stops everything. */
    tap_key(11); assert(cb_kid.player.playing);
    tap_btn(CB_BTN_HOME); assert(drum_sounding(36));
    turn(CB_ENC_PRESETS, 1);
    assert(!cb_kid.player.playing && !owned_count() && !drum_sounding(36) && cb_kid.card == CB_KID_LETTERS);
    /* SELECT: seventeen sounds, wrapping; a playing song continues on the new sound. */
    set_card(CB_KID_SONGS);
    tap_key(0); assert(cb_kid.player.playing);
    for (i = 1; i <= CB_KID_SOUNDS; i++) {
        turn(CB_ENC_SELECT, 1);
        assert(cb_kid.sound == i % CB_KID_SOUNDS && trk[0].eng_req == cb_kid_sounds[i % CB_KID_SOUNDS].engine);
        assert(cb_kid.player.playing && cb_kid.player.max_harmony == cb_kid_sounds[i % CB_KID_SOUNDS].harmony);
        assert(!strcmp(cb_snapshot.kid.sound_name, cb_kid_sounds[i % CB_KID_SOUNDS].name));
    }
    turn(CB_ENC_SELECT, -1); assert(cb_kid.sound == CB_KID_SOUNDS - 1);
    run_ms(500); assert(cb_kid.player.playing && owned_count());
    /* K1: song speed 50..150 % in 10 % steps, with a 1.5 s toast. */
    turn(CB_ENC_K1, -1); assert(cb_kid.speed == 90 && cb_kid.player.speed == 90 && cb_snapshot.kid.speed_toast);
    assert(cb_snapshot.kid.speed == 9);
    turn(CB_ENC_K1, -20); assert(cb_kid.speed == 50);
    turn(CB_ENC_K1, 30); assert(cb_kid.speed == 150 && cb_kid.player.speed == 150);
    run_ms(1450); assert(cb_snapshot.kid.speed_toast);
    run_ms(100); assert(!cb_snapshot.kid.speed_toast);
    /* K2-K4 and ALGORITHM do nothing. */
    card = cb_kid.card;
    turn(CB_ENC_K2, 3); turn(CB_ENC_K3, -2); turn(CB_ENC_K4, 5); turn(CB_ENC_ALGORITHM, 4);
    assert(cb_kid.card == card && cb_kid.sound == CB_KID_SOUNDS - 1 && cb_kid.speed == 150 && cb_kid.player.playing);
    puts("Kidboy encoders: PRESETS cards/wrap/stop, SELECT sounds keep the song, K1 speed+toast, others ignored PASS");
}

static void test_songs_card(void)
{
    uint32_t i;
    fresh(); run_ms(2400);
    assert(cb_kid.card == CB_KID_SONGS);
    tap_key(0);
    assert(cb_kid.player.playing && cb_kid.player.song == 0 && cb_snapshot.kid.playing);
    assert(!strcmp(cb_snapshot.kid.title, "TWINKLE TWINKLE") && owned(60));
    assert(cb_pad_claim[CB_KID_OWNER_SONG - 1][60 >> 3] & (1u << (60 & 7))); /* melody owner 24 */
    run_ms(2000);
    assert(cb_snapshot.kid.progress > 0 && cb_snapshot.kid.beat > 0);
    tap_key(0); /* same key again = stop */
    assert(!cb_kid.player.playing && !owned_count());
    tap_key(3); tap_key(26); /* another key = switch */
    assert(cb_kid.player.playing && cb_kid.player.song == 26 && !strcmp(cb_snapshot.kid.title, "ROCK-A-BYE BABY"));
    tap_key(26);
    /* Every song key starts its own song; a whole song ends by itself. */
    for (i = 0; i < CB_KID_SONG_PADS; i++) {
        tap_key((uint8_t)i);
        assert(cb_kid.player.song == i && !strcmp(cb_snapshot.kid.title, cb_kid_song_titles[i]));
    }
    tap_key(26);
    turn(CB_ENC_K1, 5); tap_key(1); /* HOT CROSS BUNS at 150 % */
    for (i = 0; i < 300 && cb_kid.player.playing; i++) run_ms(100);
    assert(!cb_kid.player.playing && !owned_count());
    puts("Kidboy SONGS: 27 songs by key, same key stops, another switches, natural end, owners PASS");
}

static void test_letters_card(void)
{
    static const uint8_t pitch[15] = {60, 62, 64, 65, 67, 69, 71, 72, 74, 76, 77, 79, 81, 83, 84};
    uint32_t i;
    fresh(); set_card(CB_KID_LETTERS);
    for (i = 0; i < 26; i++) {
        uint8_t p = pitch[i % 15];
        tap_key((uint8_t)i);
        assert(cb_snapshot.kid.glyph[0] == 'A' + (char)i && !cb_snapshot.kid.glyph[1]);
        assert(cb_snapshot.kid.letter == i && cb_snapshot.kid.glyph_color == p % 12);
        assert(owned(p) && owned_count() == 1 && voice_active());
        assert(cb_pad_claim[CB_KID_OWNER_BLIP - 1][p >> 3] & (1u << (p & 7)));
        assert(clip_now() == (int)(CB_SPEECH_A + i));
        run_ms(400); assert(owned(p));
        run_ms(120); assert(!owned(p)); /* 500 ms note */
    }
    /* Letter Q: D4, the Q clip; a new letter replaces the clip. */
    tap_key(16); assert(owned(62) && clip_now() == CB_SPEECH_Q);
    tap_key(17); assert(!owned(62) && owned(64) && clip_now() == CB_SPEECH_R);
    /* Pad 26: the ABC song with its letters; any letter key stops it first. */
    run_ms(1000);
    tap_key(26);
    assert(cb_kid.player.playing && cb_kid.player.song == CB_KID_SONG_ABC && cb_snapshot.kid.letter == 0); /* {show:A} at once */
    for (i = 0; i < 60 && cb_snapshot.kid.letter != 3; i++) run_ms(100);
    assert(cb_snapshot.kid.letter == 3 && cb_snapshot.kid.glyph[0] == 'D');
    tap_key(5);
    assert(!cb_kid.player.playing && cb_snapshot.kid.letter == 5 && owned_count() == 1 && owned(69));
    puts("Kidboy LETTERS: A-Z glyph/colour/strip, C-major note 500 ms v80, speech, Q, ABC SONG, key stops song PASS");
}

static void test_numbers_card(void)
{
    static const uint8_t col[5] = {60, 62, 64, 65, 67};
    uint32_t i;
    fresh(); set_card(CB_KID_NUMBERS);
    /* Number 7: numeral, speech, then one dot per 150 ms from 400 ms. */
    tap_key(7);
    assert(!strcmp(cb_snapshot.kid.glyph, "7") && cb_snapshot.kid.glyph_color == CB_KID_GLYPH_NONE);
    assert(cb_snapshot.kid.dots_total == 7 && cb_snapshot.kid.dots_lit == 0 && clip_now() == CB_SPEECH_N7);
    assert(!owned_count());
    run_ms(390); assert(cb_snapshot.kid.dots_lit == 0);
    for (i = 0; i < 7; i++) {
        uint32_t t = 400u + 150u * i, now = fm1_ms - cb_kid.dot_at;
        run_ms(t + 5 - now);
        assert(cb_snapshot.kid.dots_lit == i + 1 && owned(col[i % 5]));
        assert(voice_active());
    }
    assert(cb_snapshot.kid.dots_lit == 7);
    run_ms(200); assert(!owned_count());
    /* Every number speaks (task 2540): 0..10 from the bank, 11..25 built in; two digits from 10. */
    tap_key(0); assert(!strcmp(cb_snapshot.kid.glyph, "0") && clip_now() == CB_SPEECH_N0 && !cb_snapshot.kid.dots_total);
    tap_key(10); assert(!strcmp(cb_snapshot.kid.glyph, "10") && clip_now() == CB_SPEECH_N10);
    for (i = 11; i <= 25; i++) {
        char text[3] = {(char)('0' + i / 10), (char)('0' + i % 10), 0};
        tap_key((uint8_t)i); assert(!strcmp(cb_snapshot.kid.glyph, text) && clip_now() == (int)(CB_SPEECH_N11 + i - 11));
        run_ms(50);
        assert(cb_speech_busy());
    }
    run_ms(1500); assert(!cb_speech_busy()); /* a built-in clip ends by itself */
    tap_key(25); assert(!strcmp(cb_snapshot.kid.glyph, "25") && clip_now() == CB_SPEECH_N25);
    run_ms(400u + 150u * 25u); assert(cb_snapshot.kid.dots_lit == 25);
    /* K1 speed also paces the dot count (task 2540): 50 % doubles each step, 150 % shortens it. */
    turn(CB_ENC_K1, -5); assert(cb_kid.speed == 50);
#define DOT_AT(t) run_ms((t) - (fm1_ms - cb_kid.dot_at))
    tap_key(3); DOT_AT(790); assert(cb_snapshot.kid.dots_lit == 0);
    DOT_AT(810); assert(cb_snapshot.kid.dots_lit == 1);
    DOT_AT(1090); assert(cb_snapshot.kid.dots_lit == 1);
    DOT_AT(1110); assert(cb_snapshot.kid.dots_lit == 2);
    turn(CB_ENC_K1, 10); assert(cb_kid.speed == 150);
    tap_key(3); DOT_AT(255); assert(cb_snapshot.kid.dots_lit == 0);
    DOT_AT(275); assert(cb_snapshot.kid.dots_lit == 1);
#undef DOT_AT
    turn(CB_ENC_K1, -5); assert(cb_kid.speed == 100);
    /* Pad 26: COUNT TO 25 (each number said and shown); a number key stops it. */
    tap_key(26);
    assert(cb_kid.player.playing && cb_kid.player.song == CB_KID_SONG_COUNT10);
    for (i = 0; i < 60 && strcmp(cb_snapshot.kid.glyph, "2"); i++) run_ms(100);
    assert(!strcmp(cb_snapshot.kid.glyph, "2") && cb_snapshot.kid.dots_lit == 2 && clip_now() == CB_SPEECH_N2);
    for (i = 0; i < 400 && strcmp(cb_snapshot.kid.glyph, "17"); i++) run_ms(100);
    assert(!strcmp(cb_snapshot.kid.glyph, "17") && clip_now() == CB_SPEECH_N11 + 6 && cb_kid.player.playing);
    for (i = 0; i < 400 && strcmp(cb_snapshot.kid.glyph, "25"); i++) run_ms(100);
    assert(!strcmp(cb_snapshot.kid.glyph, "25") && clip_now() == CB_SPEECH_N25);
    tap_key(3); assert(!cb_kid.player.playing && !strcmp(cb_snapshot.kid.glyph, "3"));
    puts("Kidboy NUMBERS: numeral, speech 0-25, dot timing/notes by column and K1 speed, 7, COUNT TO 25, key stops song PASS");
}

static void test_piano_card(void)
{
    static const char *const names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    uint32_t i;
    fresh(); set_card(CB_KID_PIANO);
    for (i = 0; i < CB_PAD_COUNT; i++) {
        uint8_t p = (uint8_t)(53 + i);
        press((uint8_t)i);
        assert(owned(p) && cb_snapshot.kid.piano_keys == 1u << i && !strcmp(cb_snapshot.kid.glyph, names[p % 12]));
        assert(cb_snapshot.kid.glyph_color == p % 12 && clip_now() == -1);
        assert(cb_pad_claim[i][p >> 3] & (1u << (p & 7))); /* panel owner pad + 1 */
        run_ms(200); assert(owned(p)); /* held: sustains */
        lift((uint8_t)i);
        assert(!owned(p) && !cb_snapshot.kid.piano_keys);
    }
    /* Chords of held keys; pad 26 is a key like the others (G5). */
    press(0); press(4); press(26);
    assert(owned(53) && owned(57) && owned(79) && cb_snapshot.kid.piano_keys == ((1u << 0) | (1u << 4) | (1u << 26)));
    assert(!cb_kid.player.playing);
    keys(0); assert(!owned_count());
    puts("Kidboy PIANO: 27 real pitches F3-G5, note on/off, names with sharps, chords, pad 26 PASS");
}

static void test_buttons_and_stop(void)
{
    uint32_t i;
    uint8_t card;
    fresh(); run_ms(2400);
    /* Every one of the 12 buttons is a drum on every card, never a page. */
    for (card = 0; card < CB_KID_CARDS; card++) {
        set_card(card);
        for (i = 0; i < 12; i++) {
            tap_btn((uint8_t)i);
            assert(drum_sounding(cb_kid_drum_note[i]) && cb_kid.card == card);
            btns(1u << i); run_ms(2000); btns(0); /* a long hold or a tap does nothing else */
            assert(cb_kid.card == card && !cb_snapshot.kid.card_splash);
        }
        cb_app_panic(); run_ms(10);
    }
    /* OCT- and OCT+ each stop everything: song, speech, notes, drums. */
    for (i = 0; i < 2; i++) {
        set_card(CB_KID_LETTERS);
        tap_key(26); run_ms(300);
        tap_btn(CB_BTN_HOME);
        set_card(CB_KID_PIANO); press(5);
        set_card(CB_KID_LETTERS); tap_key(0); tap_btn(CB_BTN_REC); /* letter + its speech + crash */
        assert(clip_now() >= 0 && drum_sounding(49) && owned_count());
        tap_btn(i ? CB_BTN_OCT_PLUS : CB_BTN_OCT_MINUS);
        assert(!cb_kid.player.playing && clip_now() == -1 && !owned_count() && !cb_platform_drum_active());
        keys(0);
    }
    /* Both OCT: the input layer's PANIC, again only a stop, even when held long. */
    set_card(CB_KID_SONGS); tap_key(2); tap_btn(CB_BTN_SAVE);
    btns(1u << CB_BTN_OCT_MINUS); btns((1u << CB_BTN_OCT_MINUS) | (1u << CB_BTN_OCT_PLUS));
    assert(!cb_kid.player.playing && !owned_count() && !cb_platform_drum_active());
    run_ms(10000);
    assert(cb_kid.card == CB_KID_SONGS && !cb_snapshot.kid.card_splash);
    btns(0);
    /* A queue overflow is a PANIC that also recovers lost releases. */
    tap_key(4); assert(cb_kid.player.playing);
    btns(1u << CB_BTN_GLO);
    {
        cb_event_t e = {0};
        e.kind = CB_EV_ENCODER; e.id = CB_ENC_K2; e.delta = 1;
        for (i = 0; i < 200; i++) cb_input_push(&e);
    }
    run_ms(5);
    assert(!cb_kid.player.playing && cb_kid.buttons == (1u << CB_BTN_GLO));
    btns(0); run_ms(5); assert(!cb_kid.buttons);
    puts("Kidboy buttons: 12 drums on every card, no pages, OCT-/OCT+ stop, both-OCT PANIC long hold, overflow PASS");
}

static void test_midi_and_quiet(void)
{
    uint32_t w, i, on = 0, off = 0;
    fresh(); run_ms(2400);
    /* MIDI in plays the sound; clock and transport are ignored. */
    tap_key(0); assert(cb_kid.player.playing);
    web_midi(0x91, 72, 90); run_ms(3);
    assert(owned(72));
    web_midi(0xF8, 0, 0); web_midi(0xFC, 0, 0); web_midi(0xFA, 0, 0); run_ms(600);
    assert(cb_kid.player.playing && owned(72));
    web_midi(0x81, 72, 0); run_ms(3); assert(!owned(72));
    tap_key(0);
    /* MIDI out: panel owners on channel 1; drums and speech are local only. */
    usb.config = 1;
    w = cb_midi_w;
    set_card(CB_KID_PIANO); press(7); lift(7);
    tap_btn(CB_BTN_HOME);
    set_card(CB_KID_LETTERS); tap_key(1); run_ms(600);
    for (i = w; i != cb_midi_w; i++) {
        uint32_t e = cb_midi_queue[i % CB_MIDI_QUEUE], st = (e >> 8) & 255, n = (e >> 16) & 255;
        if (st == 0x90) { assert(n == 60 || n == 62); on++; }
        else if (st == 0x80) { assert(n == 60 || n == 62); off++; }
        else assert(st == 0xB0); /* PANIC cleanup on card change */
    }
    assert(on == 2 && off == 2);
    usb.config = 0; cb_midi_r = cb_midi_w;
    /* Quiet detection sees drums and speech, not only part 0 voices. */
    cb_app_panic(); settle(); assert(cb_platform_quiet());
    cb_platform_drum(36, 110); run_ms(3); assert(!cb_platform_quiet() && cb_platform_drum_active());
    run_ms(100); assert(!cb_platform_quiet());
    cb_app_panic(); settle(); assert(cb_platform_quiet());
    cb_speech_play(CB_SPEECH_CHEER); assert(!cb_platform_quiet());
    cb_speech_stop(); settle(); assert(cb_platform_quiet());
    puts("Kidboy MIDI/quiet: MIDI in plays, clock ignored, channel-1 out for keys only, drums/speech not quiet PASS");
}

static uint8_t sysex(const uint8_t *p, uint32_t n)
{
    assert(cb_backup_command(0x60, p, n) && sysex_cmd == 0x61);
    return sysex_reply[0];
}
static void test_backup_protocol(void)
{
    uint8_t p[32], record[CB_KID_RECORD_SIZE];
    cb_kid_session_t s = {CB_KID_NUMBERS, 5, 120};
    uint32_t i;
    fresh(); run_ms(2400);
    turn(CB_ENC_PRESETS, 1); wait_quiet_save();
    /* Read: the live session, 16 bytes in one chunk. */
    p[0] = 0; p[1] = CB_STORE_KID; cb_put16(p + 2, 0);
    assert(sysex(p, 4) == CB_OK && sysex_len == 6 + CB_KID_RECORD_SIZE && cb_get16(sysex_reply + 2) == CB_KID_RECORD_SIZE);
    assert(!memcmp(sysex_reply + 6, kid_record, CB_KID_RECORD_SIZE));
    p[0] = 4; assert(sysex(p, 2) == CB_OK);
    /* ChordBoy's objects (bank 0, session 1, patches 2/3, origin 4, CBSQ 5, CBRT 6,
     * slots 16..31) are refused, for reading and for writing. */
    for (i = 0; i < 32; i++) {
        uint32_t reads = store_reads;
        p[0] = 0; p[1] = (uint8_t)i; cb_put16(p + 2, 0);
        assert(sysex(p, 4) == CB_INVALID && store_reads == reads);
        p[0] = 1; cb_put16(p + 2, 147); cb_put32(p + 4, 0);
        assert(sysex(p, 8) == CB_INVALID);
    }
    assert(!foreign_access);
    /* Restore: validated, written, then applied at the control boundary. */
    assert(cb_kid_session_encode(&s, record, sizeof record) == CB_OK);
    p[0] = 1; p[1] = CB_STORE_KID; cb_put16(p + 2, CB_KID_RECORD_SIZE); cb_put32(p + 4, cb_record_crc(record, sizeof record));
    assert(sysex(p, 8) == CB_OK);
    p[0] = 2; cb_put16(p + 2, 0); memcpy(p + 4, record, 16);
    assert(sysex(p, 20) == CB_OK);
    tap_key(3); /* busy while a song plays */
    p[0] = 3; assert(sysex(p, 2) == CB_BUSY);
    tap_key(3); settle(); run_ms(1100);
    assert(sysex(p, 2) == CB_OK && kid_record_len == 16 && !memcmp(kid_record, record, 16));
    run_ms(3);
    assert(cb_kid.card == CB_KID_NUMBERS && cb_kid.sound == 5 && cb_kid.speed == 120);
    assert(trk[0].eng_req == cb_kid_sounds[5].engine && !strcmp(cb_snapshot.message, "RESTORED"));
    /* A bad CRC or an invalid record never reaches the store. */
    i = store_writes;
    p[0] = 1; cb_put16(p + 2, CB_KID_RECORD_SIZE); cb_put32(p + 4, 0x12345678u); assert(sysex(p, 8) == CB_OK);
    p[0] = 2; cb_put16(p + 2, 0); memcpy(p + 4, record, 16); assert(sysex(p, 20) == CB_OK);
    p[0] = 3; assert(sysex(p, 2) == CB_INVALID && store_writes == i);
    record[8] = 9; cb_put32(record + 12, cb_record_crc(record, 12));
    p[0] = 1; cb_put16(p + 2, CB_KID_RECORD_SIZE); cb_put32(p + 4, cb_record_crc(record, 16)); assert(sysex(p, 8) == CB_OK);
    p[0] = 2; cb_put16(p + 2, 0);
    p[0] = 2; memcpy(p + 4, record, 16); assert(sysex(p, 20) == CB_OK);
    p[0] = 3; assert(sysex(p, 2) == CB_INVALID && store_writes == i);
    p[0] = 4; assert(sysex(p, 2) == CB_OK && !cb_backup_busy);
    puts("Kidboy backup protocol: KBS1 read/restore, ChordBoy ids 0-31 refused, busy/CRC/invalid guards PASS");
}

/* Deterministic toddler play: dense panel bursts, held chords, fast sound and
 * speed changes under a song, card changes without releasing, then a quiet
 * save and a real reinitialization from the captured KBS1 bytes. */
static uint32_t mash_rng = 2508;
static uint32_t mash_random(void)
{
    mash_rng ^= mash_rng << 13; mash_rng ^= mash_rng >> 17; mash_rng ^= mash_rng << 5;
    return mash_rng;
}
static void check_fresh_pixels(void)
{
    static uint16_t incremental[240 * 240];
    memcpy(incremental, host_fb, sizeof incremental);
    cb_render(&cb_snapshot, cb_splash_running, fm1_ms, 1);
    assert(!memcmp(incremental, host_fb, sizeof incremental));
}
static void test_toddler_play(void)
{
    uint32_t i, card, held = (1u << 0) | (1u << 7) | (1u << 11) | (1u << 26);
    fresh(); run_ms(2500);
    /* A song survives sound/speed wheel spinning and twelve drum hits. */
    tap_key(0);
    for (i = 0; i < 120; i++) {
        turn(CB_ENC_SELECT, i & 1 ? -3 : 4);
        turn(CB_ENC_K1, i & 1 ? -2 : 3);
        tap_btn((uint8_t)(i % 12));
        run_ms(10);
        assert(cb_kid.player.playing);
    }
    /* Switch cards mid-song with multiple keys held, then release on the new
     * card. Those releases must never leave claims from the previous card. */
    keys(held);
    for (card = 1; card <= 4; card++) {
        turn(CB_ENC_PRESETS, 1);
        assert(!cb_kid.player.playing && !owned_count() && !cb_kid.piano);
        keys(0); keys(held);
    }
    keys(0); tap_btn(CB_BTN_OCT_MINUS);
    for (card = 0; card < CB_KID_CARDS; card++) {
        set_card((uint8_t)card);
        for (i = 0; i < 600; i++) {
            uint32_t r = mash_random();
            /* Render every 15 ms, with rapid press/release pairs latched
             * before a poll as well as held keys and button combinations. */
            web_keys(r & ((1u << 27) - 1u));
            if (i % 3 == 0) web_keys(0);
            web_buttons((r >> 16) & 0x3fffu);
            web_enc(CB_ENC_SELECT, (int32_t)(r % 7u) - 3);
            web_enc(CB_ENC_K1, (int32_t)(r % 11u) - 5);
            if (i % 19 == 0) web_enc(CB_ENC_PRESETS, 1);
            run_ms(15);
            assert(cb_kid.card < CB_KID_CARDS && cb_kid.sound < CB_KID_SOUNDS);
            assert(cb_kid.speed >= 50 && cb_kid.speed <= 150);
            assert(cb_kid.dots_lit <= cb_kid.dots_total && cb_kid.dots_total <= 25);
            if (i % 31 == 0) check_fresh_pixels();
        }
        keys(0); btns(0); tap_btn(CB_BTN_OCT_PLUS); run_ms(100);
        assert(!owned_count() && !cb_kid.piano && !cb_kid.player.playing);
        assert(!cb_speech_busy() && !cb_platform_drum_active());
        for (i = 0; i < 128; i++) assert(!cb_pending_note[i]);
        settle(); assert(cb_platform_quiet());
    }
    set_card(CB_KID_PIANO); turn(CB_ENC_SELECT, 6 - cb_kid.sound);
    turn(CB_ENC_K1, (120 - cb_kid.speed) / 10);
    wait_quiet_save();
    assert(!cb_session_dirty && !foreign_access);
    boot();
    assert(cb_kid.card == CB_KID_PIANO && cb_kid.sound == 6 && cb_kid.speed == 120);
    keys(held); run_ms(1000); assert(cb_kid.piano == held && owned_count() == 4);
    keys(0); assert(!owned_count());
    puts("Kidboy toddler play: 2400 dense bursts, wheel/song/drums, held-key card changes, fresh LCD pixels, quiet recovery, saved-record reboot PASS");
}

int main(void)
{
    load_speech();
    assert(speech_loaded);
    test_sound_table();
    test_record();
    test_boot_and_persistence();
    test_encoders();
    test_songs_card();
    test_letters_card();
    test_numbers_card();
    test_piano_card();
    test_buttons_and_stop();
    test_midi_and_quiet();
    test_backup_protocol();
    test_toddler_play();
    assert(cb_kid_calibration(0, 9999) == 0 && cb_kid_calibration(1, 2999) == 1 && cb_kid_calibration(1, 3000) == 2);
    printf("Kidboy app PASS (app state %zu B, player %zu B, snapshot %zu B)\n",
           sizeof cb_kid, sizeof cb_kid.player, sizeof(cb_kid_screen_t));
    return 0;
}
