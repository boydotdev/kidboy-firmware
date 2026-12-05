/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
/* Composition: include after sound.c; Felucca's tracks stay private here. */
#include "kid_drums.h"
const uint8_t cb_kid_drum_note[CB_BUTTON_COUNT] = {
    45, 50, 63, 64, 75, 56, 36, 38, 42, 46, 39, 49, 0, 0
};
const uint8_t cb_kid_drum_velocity[CB_BUTTON_COUNT] = {
    96, 96, 96, 96, 96, 96, 110, 110, 96, 96, 110, 96, 0, 0
};
const char cb_kid_drum_name[CB_BUTTON_COUNT][12] = {
    "LOW TOM", "HIGH TOM", "HIGH CONGA", "LOW CONGA", "CLAVES", "COWBELL",
    "KICK", "SNARE", "CLOSED HAT", "OPEN HAT", "CLAP", "CRASH", "", ""
};

/* The kit's sound: its KIT/TUNE/TONE/DECY/SNAP/ACC/KICK/DRV and hit envelope.
 * Lanes re-derive their coefficients from these on the next hit. */
static void cb_kid_drum_load(track_t *t, const preset_t *p)
{
    uint32_t i;
    for (i = 0; i < 8; i++) t->p[P_E0+i] = p->e[i];
    for (i = 0; i < 4; i++) t->p[P_ATK+i] = p->env[i];
}

cb_result_t cb_platform_drum_kit(uint8_t kit)
{
    track_t *t = &trk[1];
    if (kit >= CB_KID_DRUM_KITS || kit >= ENGINES[ENGI_DRUM]->npresets ||
        t->p[P_MUTE] || t->engine != ENGI_DRUM) return CB_INVALID;
    cb_kid_drum_load(t, &ENGINES[ENGI_DRUM]->presets[kit]);
    cb_audio_revision++;
    return CB_OK;
}

cb_result_t cb_platform_drum_enable(uint8_t on)
{
    track_t *t = &trk[1];
    uint32_t i;
    const preset_t *p = &ENGINES[ENGI_DRUM]->presets[0];
    if (on > 1) return CB_INVALID;
    if (on && !t->p[P_MUTE] && t->engine == ENGI_DRUM) return CB_OK;
    /* No fade or pending notes on this private one-shot part. Resetting on exit
     * also restores the muted power-on parameters and releases every voice. */
    trk_all_off(t);
    memset(t, 0, sizeof *t);
    eng_mem_owner[1] = 0;
    for (i = 0; i < P_E0; i++) t->p[i] = TP[i].def;
    t->p[P_MUTE] = !on;
    if (on) {
        t->eng_req = ENGI_DRUM;
        for (i = P_E0; i < P_COUNT; i++) t->p[i] = ENGINES[ENGI_DRUM]->edit[i-P_E0].def;
        cb_kid_drum_load(t, p);
        t->p[P_LEVEL] = 96; /* conservative starting balance; speaker tuning: 2504 */
        t->p[P_REV] = 10;
        engine_block(t); /* no active voices: claim DRUM memory synchronously */
    }
    cb_audio_revision++;
    return CB_OK;
}

void cb_platform_drum(uint8_t note, uint8_t velocity)
{
    track_t *t = &trk[1];
    if (t->p[P_MUTE] || t->engine != ENGI_DRUM || note < 35 || note > 81 || !velocity) return;
    cb_audio_revision++;
    trk_note_on(t, note, velocity > 127 ? 127 : velocity);
    trk_note_off(t, note); /* one-shot keeps ringing, but is immediately stealable */
}

uint8_t cb_platform_drum_active(void)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++) if (trk[1].v[i].active) return 1;
    return 0;
}
