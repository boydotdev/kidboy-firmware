/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
/* Felucca track_t stays private: part 0 plays the kid sound, part 1 the drums
 * (kid_drums.c). Only factory presets are loaded; nothing here edits a patch. */
static volatile uint32_t cb_audio_revision;
uint32_t cb_platform_audio_revision(void) { return cb_audio_revision; }
static uint8_t cb_pending_note[128], cb_have_pending;
void cb_platform_note(uint8_t on, uint8_t n, uint8_t v)
{
    track_t *t = &trk[0];
    cb_audio_revision++;
    if (!on) {
        cb_pending_note[n] = 0;
        trk_note_off(t, n);
    } else if (t->xf_on || t->eng_req != t->engine) {
        cb_pending_note[n] = v;
        cb_have_pending = 1;
    } else
        trk_note_on(t, n, v);
}
/* Felucca's crossfade queues four notes internally. A song can own four and the
 * panel more; defer through this complete pitch set so a fade cannot truncate. */
static void cb_sound_pending(void)
{
    uint32_t i;
    if (!cb_have_pending || trk[0].xf_on || trk[0].eng_req != trk[0].engine)
        return;
    cb_have_pending = 0;
    for (i = 0; i < 128; i++)
        if (cb_pending_note[i]) {
            uint8_t v = cb_pending_note[i];
            cb_pending_note[i] = 0;
            trk_note_on(&trk[0], i, v);
        }
}
/* The USB platform ring is 64 packets. A multi-key burst/panic can exceed it.
 * This bounded app spool holds every pitch plus cleanup and drains each block.
 * A host may configure USB without reading MIDI. Never let that stop local
 * voices: recover lost musical output with downstream cleanup only. */
#define CB_MIDI_QUEUE 256u
static uint32_t cb_midi_queue[CB_MIDI_QUEUE], cb_midi_w, cb_midi_r;
void cb_platform_midi(uint8_t s, uint8_t a, uint8_t b)
{
    uint32_t cin = s >> 4;
    if (!usb.config)
        return;
    if (cb_midi_w - cb_midi_r >= CB_MIDI_QUEUE) {
        /* The audio/control context owns both writers; the USB reader cannot
         * interleave here. An already submitted packet may still arrive, so
         * follow it with cleanup, then resume new events. */
        uint32_t status = (0xB0u | CB_OUTPUT_CHANNEL) << 8;
        mo_w = mo_r;
        cb_midi_r = cb_midi_w;
        cb_midi_queue[cb_midi_w++ % CB_MIDI_QUEUE] = 11u | status | (64u << 16);
        cb_midi_queue[cb_midi_w++ % CB_MIDI_QUEUE] = 11u | status | (123u << 16);
        cb_midi_queue[cb_midi_w++ % CB_MIDI_QUEUE] = 11u | status | (120u << 16);
    }
    cb_midi_queue[cb_midi_w++ % CB_MIDI_QUEUE] =
        cin | ((uint32_t)s << 8) | ((uint32_t)a << 16) | ((uint32_t)b << 24);
}
static void cb_midi_drain(void)
{
    if (!usb.config) {
        cb_midi_r = cb_midi_w;
        return;
    }
    while (cb_midi_r != cb_midi_w && mo_w - mo_r < MQ)
        midi_out_event(cb_midi_queue[cb_midi_r++ % CB_MIDI_QUEUE]);
}
void cb_platform_silence(void)
{
    uint32_t i;
    for (i = 0; i < NPART; i++) {
        trk_all_off(&trk[i]);
        trk[i].nmono = 0;
    }
    /* Drums are one-shots: note-off alone intentionally keeps them ringing.
     * PANIC drops their voices too. */
    memset(trk[1].v, 0, sizeof trk[1].v);
    midi_bend_target[0] = 0;
    memset(cb_pending_note, 0, sizeof cb_pending_note);
    cb_have_pending = 0;
    mo_w = mo_r;
    cb_midi_r = cb_midi_w;
}
void cb_platform_bend(int16_t v) { midi_bend_target[0] = (int32_t)v * 512 / 8192; }
void cb_platform_cc(uint8_t c, uint8_t v)
{
    if (c == 128)
        mod_midi(&trk[0], 0xD0, v, 0);
    else
        mod_midi(&trk[0], 0xB0, c, v);
}
uint32_t cb_platform_lock(void) { return irq_save(); }
void cb_platform_unlock(uint32_t f) { irq_restore(f); }
static void cb_factory(uint8_t engine, uint8_t preset)
{
    track_t *t = &trk[0];
    const engine_t *e = ENGINES[engine];
    uint32_t i;
    /* Reuse Felucca's bounded four-block fade, including same-engine loads. */
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active) {
            t->xf_on = 1;
            t->xf = XF_BLOCKS;
            break;
        }
    t->eng_req = engine;
    t->preset = e->npresets ? preset % e->npresets : 0;
    for (i = 0; i < P_COUNT; i++)
        t->p[i] = i < P_E0 ? TP[i].def : e->edit[i - P_E0].def;
    if (e->npresets) {
        const preset_t *p = &e->presets[t->preset];
        static const uint8_t sends[] = {0, 24, 28, 36};
        for (i = 0; i < 8; i++)
            t->p[P_E0 + i] = p->e[i];
        for (i = 0; i < 4; i++) {
            t->p[P_ATK + i] = p->env[i];
            t->p[P_DIST + i] = p->fx[i] ? p->fx[i] - 1 : sends[i];
        }
        t->p[P_ED_FLT] = p->fenv;
    }
    t->p[P_VOICE] = V_POLY;
    t->p[P_AMODE] = 0;
    t->p[P_CHRD] = 0;
    fm6_track_loaded(t);
    engine_block(t);
}
const char *cb_platform_preset_name(uint8_t engine, uint8_t preset)
{
    if (engine >= NENGINES || engine == ENGI_DIGITAL || preset >= ENGINES[engine]->npresets)
        return 0;
    return ENGINES[engine]->presets[preset].name;
}
cb_result_t cb_platform_sound(uint8_t engine, uint8_t preset)
{
    if (!cb_platform_preset_name(engine, preset) || ENGINES[engine]->presets[preset].mono)
        return CB_INVALID;
    cb_factory(engine, preset);
    return CB_OK;
}
static void cb_sound_init(void)
{
    uint32_t i, j;
    for (i = 0; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    for (i = 0; i < NPART; i++) {
        for (j = 0; j < P_E0; j++)
            trk[i].p[j] = TP[j].def;
        trk[i].p[P_MUTE] = i != 0;
    }
    song.g[G_CLOCK] = 0; /* MIDI clock and transport are ignored */
    fm6_init();
    cb_factory(ENGI_SAMPLE, 0);
    song.master_q12 = 2048;
}

static volatile uint8_t cb_audio_nonzero;
/* After the master, before the DAC: speech joins the speaker output only. */
static void cb_audio_observe(int32_t *out, uint32_t n)
{
    uint32_t i; uint8_t active=0;
    cb_speech_render(out, n, song.master_q12);
    for(i=0;i<2*n;i++) if(out[i]>4 || out[i]<-4) { active=1; break; }
    cb_audio_nonzero=active;
    if(active) cb_audio_revision++;
}
#define FELUCCA_AUDIO_OBSERVE(out,n) cb_audio_observe(out,n)
uint8_t cb_platform_quiet(void)
{
    uint32_t f = irq_save(), i;
    uint8_t quiet = !cb_audio_nonzero && !cb_speech_busy();
#if FELUCCA_UAC
    if(uac.alt) quiet=0; /* Never interrupt an active USB recording stream. */
#endif
    for (i = 0; i < 128; i++)
        if (cb_local_count[i] || cb_pending_note[i]) {
            quiet = 0;
            break;
        }
    for (i = 0; i < NVOICE; i++)
        if (trk[0].v[i].active || trk[1].v[i].active) {
            quiet = 0;
            break;
        }
    irq_restore(f);
    return quiet;
}
