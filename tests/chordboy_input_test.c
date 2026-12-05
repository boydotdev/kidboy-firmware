/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#include "../firmware/chordboy/input.c"
#include <assert.h>
#include <stdio.h>
static uint32_t count(cb_event_kind_t kind)
{
    cb_event_t e;
    uint32_t n = 0;
    while (cb_input_take(&e))
        n += e.kind == kind;
    return n;
}
int main(void)
{
    uint32_t i;
    cb_event_t e = {0};
    int16_t d[CB_ENCODER_COUNT] = {0};
    cb_input_reset();
    cb_input_panel(0, 1u << CB_BTN_OCT_PLUS, d, 0);
    cb_input_panel(0, 0, d, 249);
    assert(count(CB_EV_TAP) == 1);
    cb_input_reset();
    cb_input_panel(0, 1, d, 0);
    cb_input_panel(0, 0, d, 250);
    assert(count(CB_EV_TAP) == 0);
    cb_input_reset();
    cb_input_panel(0, 1, d, 0);
    cb_input_tick(399, 400);
    assert(count(CB_EV_HOLD) == 0);
    cb_input_tick(400, 400);
    assert(count(CB_EV_HOLD) == 1);
    cb_input_tick(900, 400);
    assert(count(CB_EV_HOLD) == 0);
    cb_input_panel(0, 0, d, 901);
    assert(count(CB_EV_TAP) == 0);
    cb_input_reset();
    cb_input_panel(0, 1, d, 0);
    cb_input_panel(1, 1, d, 20);
    cb_input_panel(0, 0, d, 40);
    assert(count(CB_EV_TAP) == 0);
    cb_input_reset();
    cb_input_panel(0, 1, d, 0);
    d[CB_ENC_K1] = -2;
    cb_input_panel(0, 1, d, 20);
    assert(cb_input_take(&e) && e.kind == CB_EV_BUTTON_DOWN);
    assert(cb_input_take(&e) && e.kind == CB_EV_ENCODER && e.delta == -2 && e.id == CB_ENC_K1);
    d[CB_ENC_K1] = 0;
    cb_input_panel(0, 0, d, 30);
    assert(count(CB_EV_TAP) == 0);
    cb_input_reset();
    cb_input_panel(0, 1u << CB_BTN_OCT_PLUS, d, 0);
    d[CB_ENC_K1] = 1;
    cb_input_panel(0, 0, d, 30); /* knob and release sampled together */
    assert(count(CB_EV_TAP) == 0);
    d[CB_ENC_K1] = 0;
    cb_input_reset();
    cb_input_panel(0, 1u << CB_BTN_OCT_MINUS, d, 0);
    cb_input_panel(1u << 7, 0, d, 30); /* pad and release sampled together */
    assert(count(CB_EV_TAP) == 0);
    cb_input_reset();
    cb_input_panel(0, (1u << CB_BTN_OCT_PLUS) | (1u << CB_BTN_OCT_MINUS), d, 0);
    assert(count(CB_EV_PANIC) == 1);
    cb_input_panel(0, 1u << CB_BTN_OCT_MINUS, d, 20);
    cb_input_tick(500, 400);
    assert(count(CB_EV_HOLD) == 0);
    cb_input_panel(0, 0, d, 530);
    assert(count(CB_EV_TAP) == 0);
    cb_input_reset();
    cb_input_panel(0, 1u << CB_BTN_GLO, d, 0);
    cb_input_panel(0, (1u << CB_BTN_GLO) | 1u, d, 10);
    cb_input_panel(0, 0, d, 20);
    assert(count(CB_EV_TAP) == 0);
    cb_input_reset();
    cb_input_panel(0, 1, d, 0xFFFFFFF0u);
    cb_input_panel(0, 0, d, 20);
    assert(count(CB_EV_TAP) == 1);
    cb_input_reset();
    cb_input_panel((1u << 27) - 1, 0, d, 0);
    assert(count(CB_EV_PAD_DOWN) == 27);
    cb_input_panel(0, 0, d, 1);
    assert(count(CB_EV_PAD_UP) == 27);
    cb_input_reset();
    for (i = 0; i < 128; i++)
        assert(cb_input_push(&e) == CB_OK);
    assert(cb_input_push(&e) == CB_BUSY);
    assert(cb_input_take(&e) && e.kind == CB_EV_PANIC);
    assert(!cb_input_take(&e));
    cb_input_reset();
    cb_input_panel_edges(0, 0, 1, 1, d, 10);
    assert(cb_input_take(&e) && e.kind == CB_EV_PAD_DOWN);
    assert(cb_input_take(&e) && e.kind == CB_EV_BUTTON_DOWN);
    assert(cb_input_take(&e) && e.kind == CB_EV_PAD_UP);
    assert(cb_input_take(&e) && e.kind == CB_EV_BUTTON_UP);
    assert(!cb_input_take(&e)); /* pad consumed button tap */
    puts("ChordBoy input: tap/hold, wrap, combos, pads, signed detents, overflow "
         "PASS");
    return 0;
}
