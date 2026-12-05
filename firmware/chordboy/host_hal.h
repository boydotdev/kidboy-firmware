/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#include <stdint.h>
#include <string.h>
/* Felucca host approach: omit target-only annotations. Simulated buffers here
 * retain their natural element/union alignment; flash scratch is not linked. */
#define __attribute__(x)
#include "felucca_tables.h"
#define memset felucca_memset
#define memcpy felucca_memcpy
#define memcmp felucca_memcmp
#include "../src/libc.c"
#undef memset
#undef memcpy
#undef memcmp
static struct {
    volatile uint32_t notes, buttons, pressed, released, notes_pressed;
} fm1_in;
static uint32_t host_ticks;
#define FM1_TICKS_PER_US 24u
static uint32_t fm1_ticks(void) { return host_ticks; }
static void fm1_delay_ms(uint32_t ms) { (void)ms; }
static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t f) { (void)f; }
static int32_t host_detents[7];
static int32_t fm1_enc_take(uint32_t e)
{
    int32_t d = host_detents[e];
    host_detents[e] = 0;
    return d;
}
static uint16_t host_fb[240 * 240];
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    uint32_t i, j;
    for (j = y; j < y + h && j < 240; j++)
        for (i = x; i < x + w && i < 240; i++)
            host_fb[j * 240 + i] = (uint16_t)((c >> 8) | (c << 8));
}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{
    uint32_t i, j;
    for (j = 0; j < h && y + j < 240; j++)
        for (i = 0; i < w && x + i < 240; i++)
            host_fb[(y + j) * 240 + x + i] = p[j * w + i];
}
static void lcd_sync(void) {}
#include "../src/gfx.c"
#define FM1_AUDIO_HALF 1u
static uint32_t host_half;
static uint8_t fm1_audio_pending(void) { return FM1_AUDIO_HALF; }
static void fm1_audio_ack_aux(uint8_t p) { (void)p; }
static uint32_t fm1_audio_free_half(void) { return host_half; }
static void fm1_audio_ack_half(void) {}
static void fm1_audio_init(int32_t *b, uint32_t n, void (*f)(void), uint32_t p)
{
    (void)b;
    (void)n;
    (void)f;
    (void)p;
}
void isr_alnk0(void) {}
