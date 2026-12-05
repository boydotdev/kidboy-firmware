/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#include "output.h"
#include "platform.h"
/* Panel and raw input claims survive local voice stealing. No heap, no eviction. */
static uint8_t cb_pad_claim[CB_PAD_COUNT][16], cb_raw_claim[2][16][16], cb_raw_down[2][16][16];
static uint8_t cb_local_count[128], cb_send_count[128], cb_sustain[2][16];
static uint8_t *cb_claim(cb_owner_t owner, uint8_t note, uint8_t *send)
{
    uint32_t v;
    *send = owner >= 1 && owner <= CB_PAD_COUNT;
    if (*send)
        return &cb_pad_claim[owner - 1][note >> 3];
    if (owner < 0x100 || owner >= 0x1100)
        return 0;
    v = owner - 0x100;
    return &cb_raw_claim[v / 2048][(v % 2048) / 128][note >> 3];
}
static void cb_on(void *ctx, cb_owner_t owner, uint8_t n, uint8_t v, uint8_t retrigger)
{
    uint8_t send, *p, bit;
    (void)ctx;
    if (n > 127 || !v || v > 127)
        return;
    p = cb_claim(owner, n, &send);
    if (!p)
        return;
    bit = (uint8_t)(1u << (n & 7));
    if (*p & bit) {
        if (retrigger) {
            cb_platform_note(0, n, 0);
            cb_platform_note(1, n, v);
            if (send) {
                cb_platform_midi(0x80 | CB_OUTPUT_CHANNEL, n, 0);
                cb_platform_midi(0x90 | CB_OUTPUT_CHANNEL, n, v);
            }
        }
        return;
    }
    *p |= bit;
    if (!cb_local_count[n]++)
        cb_platform_note(1, n, v);
    if (send && !cb_send_count[n]++)
        cb_platform_midi(0x90 | CB_OUTPUT_CHANNEL, n, v);
}
static void cb_off(void *ctx, cb_owner_t owner, uint8_t n)
{
    uint8_t send, *p, bit;
    (void)ctx;
    if (n > 127)
        return;
    p = cb_claim(owner, n, &send);
    if (!p)
        return;
    bit = (uint8_t)(1u << (n & 7));
    if (!(*p & bit))
        return;
    *p &= (uint8_t)~bit;
    if (cb_local_count[n] && !--cb_local_count[n])
        cb_platform_note(0, n, 0);
    if (send && cb_send_count[n] && !--cb_send_count[n])
        cb_platform_midi(0x80 | CB_OUTPUT_CHANNEL, n, 0);
}
cb_note_sink_t cb_output_sink(void)
{
    cb_note_sink_t s = {0, cb_on, cb_off};
    return s;
}
void cb_output_panic(void)
{
    uint32_t i, s, c, n;
    cb_platform_silence(); /* Clear stale queued traffic BEFORE emitting cleanup. */
    for (i = 0; i < 128; i++) {
        if (cb_send_count[i])
            cb_platform_midi(0x80 | CB_OUTPUT_CHANNEL, (uint8_t)i, 0);
        cb_send_count[i] = 0;
        cb_local_count[i] = 0;
    }
    for (i = 0; i < CB_PAD_COUNT; i++)
        for (n = 0; n < 16; n++)
            cb_pad_claim[i][n] = 0;
    for (s = 0; s < 2; s++)
        for (c = 0; c < 16; c++) {
            cb_sustain[s][c] = 0;
            for (n = 0; n < 16; n++)
                cb_raw_claim[s][c][n] = cb_raw_down[s][c][n] = 0;
        }
    cb_platform_midi(0xB0 | CB_OUTPUT_CHANNEL, 64, 0);
    cb_platform_midi(0xB0 | CB_OUTPUT_CHANNEL, 123, 0);
    cb_platform_midi(0xB0 | CB_OUTPUT_CHANNEL, 120, 0);
}
void cb_output_midi(uint8_t source, uint8_t st, uint8_t a, uint8_t b)
{
    uint32_t ch = st & 15u, s = source == 2u ? 1u : 0u, n;
    uint8_t bit;
    cb_owner_t owner;
    if ((source != 1 && source != 2) || st < 0x80 || st >= 0xF0 || a > 127 || b > 127)
        return;
    owner = (cb_owner_t)(0x100 + s * 2048 + ch * 128 + a);
    bit = (uint8_t)(1u << (a & 7));
    if ((st & 0xF0) == 0x90 && b) {
        cb_raw_down[s][ch][a >> 3] |= bit;
        cb_on(0, owner, a, b, 0);
    } else if ((st & 0xF0) == 0x80 || ((st & 0xF0) == 0x90 && !b)) {
        cb_raw_down[s][ch][a >> 3] &= (uint8_t)~bit;
        if (!cb_sustain[s][ch])
            cb_off(0, owner, a);
    } else if ((st & 0xF0) == 0xB0) {
        if (a == 64) {
            cb_sustain[s][ch] = b >= 64;
            if (b < 64)
                for (n = 0; n < 128; n++)
                    if (!(cb_raw_down[s][ch][n >> 3] & (1u << (n & 7))))
                        cb_off(0, (cb_owner_t)(0x100 + s * 2048 + ch * 128 + n), (uint8_t)n);
        } else if (a == 120 || a == 123) {
            for (n = 0; n < 128; n++)
                cb_off(0, (cb_owner_t)(0x100 + s * 2048 + ch * 128 + n), (uint8_t)n);
            for (n = 0; n < 16; n++)
                cb_raw_down[s][ch][n] = 0;
            cb_sustain[s][ch] = 0;
        } else
            cb_platform_cc(a, b);
    } else if ((st & 0xF0) == 0xE0)
        cb_platform_bend((int16_t)(((int)b * 128 + a) - 8192));
    else if ((st & 0xF0) == 0xD0)
        cb_platform_cc(128, a);
}
void cb_output_pitches(uint8_t bits[16])
{
    uint32_t n;
    for (n = 0; n < 16; n++) bits[n] = 0;
    for (n = 0; n < 128; n++)
        if (cb_local_count[n]) bits[n >> 3] |= (uint8_t)(1u << (n & 7));
}
