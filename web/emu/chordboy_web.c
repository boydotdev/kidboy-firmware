/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors
 * Shared Felucca DSP/HAL simulation, with the Kidboy app composition. */
#define CHORDBOY_HOST 1
#define FELUCCA_FLASH 0
#define FELUCCA_OTA 0
#define FELUCCA_CDC 0
#define FELUCCA_UAC 0
#define FELUCCA_UART 0
#define FELUCCA_CPU2 0
#include "../../firmware/chordboy/firmware.c"
#undef __attribute__
#define EXPORT __attribute__((used, visibility("default")))
static float host_l[4096], host_r[4096];
static uint32_t host_booted, host_sample_ms;
/* The CBSP speech store image (assets/speech/speech.cbsp), loaded by the
 * host before web_boot(); the device reads it in place from flash. */
static uint8_t host_speech[CB_SPEECH_SIZE];
EXPORT uint8_t *web_speech_buffer(void) { return host_speech; }
EXPORT uint32_t web_speech_bind(void) { return cb_speech_bind(host_speech, sizeof host_speech); }
EXPORT void web_boot(void)
{
    if (host_booted)
        return;
    host_booted = 1;
    panel_init();
    palette_set(UI_GREY_INDEX);
    cb_sound_init();
    cb_app_init();
    cb_panel_start();
    cb_draw(1);
}
EXPORT void web_keys(uint32_t mask)
{
    mask &= ((1u << 27) - 1u);
    fm1_in.notes_pressed |= mask & ~fm1_in.notes;
    fm1_in.notes = mask;
}
EXPORT void web_buttons(uint32_t labels)
{
    uint32_t i, previous = fm1_in.buttons;
    fm1_in.buttons = 0;
    for (i = 0; i < NB; i++)
        if (labels & (1u << i))
            fm1_in.buttons |= 1u << panel.btn[i];
    fm1_in.pressed |= fm1_in.buttons & ~previous;
    fm1_in.released |= previous & ~fm1_in.buttons;
}
EXPORT void web_enc(uint32_t role, int32_t d)
{
    if (role < NE)
        host_detents[panel.enc[role]] += d * panel.dir[role];
}
EXPORT uint32_t web_midi(uint32_t s, uint32_t a, uint32_t b)
{
    return midi_enqueue((s >> 4) | s << 8 | a << 16 | b << 24, 1);
}
EXPORT float *web_out_l(void) { return host_l; }
EXPORT float *web_out_r(void) { return host_r; }
EXPORT void web_render(uint32_t n)
{
    uint32_t i, b;
    int32_t out[CTL * 2];
    if (n > 4096)
        n = 4096;
    web_boot();
    for (b = 0; b < n; b += CTL) {
        uint32_t k = n - b < CTL ? n - b : CTL;
        cb_panel_poll();
        mix_block(out, k);
        cb_audio_observe(out, k); /* as audio_block on the device: speech, then activity */
        for (i = 0; i < k; i++) {
            host_l[b + i] = (float)out[2 * i] / 32768.0f;
            host_r[b + i] = (float)out[2 * i + 1] / 32768.0f;
        }
        host_ticks += k * 544u;
        host_sample_ms += k * 1000u;
        fm1_ms += host_sample_ms / FS;
        host_sample_ms %= FS;
    }
    cb_app_service(fm1_ms);
    cb_draw(0);
}
EXPORT uint16_t *web_screen(void) { return host_fb; }
/* Stable small probes for headless smoke tests; no struct layout ABI. */
EXPORT uint32_t web_held_pads(void) { return cb_snapshot.held_pads; }
EXPORT uint32_t web_kid_card(void) { return cb_snapshot.kid.card; }
EXPORT uint32_t web_kid_sound(void) { return cb_snapshot.kid.sound; }
EXPORT uint32_t web_kid_playing(void) { return cb_snapshot.kid.playing; }
EXPORT uint32_t web_kid_song(void) { return cb_kid.player.playing ? cb_kid.player.song : 255u; }
EXPORT uint32_t web_kid_glyph(void) { return (uint32_t)(uint8_t)cb_snapshot.kid.glyph[0] | (uint32_t)(uint8_t)cb_snapshot.kid.glyph[1] << 8; }
EXPORT uint32_t web_kid_speech(void) { return cb_speech_busy(); }
EXPORT uint32_t web_drums_active(void) { return cb_platform_drum_active(); }
EXPORT uint32_t web_pitch_owned(uint32_t n) { return n < 128 && cb_local_count[n] != 0; }
EXPORT uint32_t web_now_ms(void) { return fm1_ms; }
EXPORT uint32_t web_sample_rate(void) { return FS; }
#ifndef __EMSCRIPTEN__
#include <stdio.h>
int main(int argc, char **argv)
{
    uint32_t i;
    FILE *f;
    web_boot();
    for (i = 0; i < 16; i++)
        web_render(4096);
    if (argc > 2 && !strcmp(argv[1], "--ppm")) {
        f = fopen(argv[2], "wb");
        if (!f)
            return 1;
        fprintf(f, "P6\n240 240\n255\n");
        for (i = 0; i < 240 * 240; i++) {
            uint16_t v = (uint16_t)((host_fb[i] >> 8) | (host_fb[i] << 8));
            uint8_t p[3] = {(uint8_t)((v >> 11) * 255 / 31), (uint8_t)(((v >> 5) & 63) * 255 / 63),
                            (uint8_t)((v & 31) * 255 / 31)};
            fwrite(p, 1, 3, f);
        }
        fclose(f);
    }
    return 0;
}
#endif
