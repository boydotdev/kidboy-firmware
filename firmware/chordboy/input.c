/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#include "input.h"
#define CB_QUEUE 128u
static cb_event_t cb_queue[CB_QUEUE];
static volatile uint32_t cb_qw, cb_qr;
static volatile uint8_t cb_overflow;
static uint32_t cb_pads, cb_buttons, cb_down_ms[CB_BUTTON_COUNT], cb_used, cb_held;
/* The platform serializes producers with IRQ save/restore. Publication follows
 * the same compiler barrier as Felucca USB rings; never enqueue from TIMER5. */
#ifndef CB_PUBLISH
#define CB_PUBLISH() ((void)0)
#endif
cb_result_t cb_input_push(const cb_event_t *e)
{
    if (!e)
        return CB_INVALID;
    if (cb_qw - cb_qr >= CB_QUEUE) {
        cb_overflow = 1;
        return CB_BUSY;
    }
    cb_queue[cb_qw % CB_QUEUE] = *e;
    CB_PUBLISH();
    cb_qw++;
    return CB_OK;
}
uint8_t cb_input_take(cb_event_t *e)
{
    if (cb_overflow) {
        cb_qr = cb_qw;
        cb_overflow = 0;
        *e = (cb_event_t){0};
        e->kind = CB_EV_PANIC;
        return 1;
    }
    if (cb_qr == cb_qw)
        return 0;
    *e = cb_queue[cb_qr % CB_QUEUE];
    CB_PUBLISH();
    cb_qr++;
    return 1;
}
void cb_input_reset(void)
{
    uint32_t i;
    cb_qw = cb_qr = cb_pads = cb_buttons = cb_used = cb_held = 0;
    cb_overflow = 0;
    for (i = 0; i < CB_BUTTON_COUNT; i++)
        cb_down_ms[i] = 0;
}
static void cb_panel_event(cb_event_kind_t k, uint8_t id, int16_t d, uint32_t ms)
{
    cb_event_t e = {0};
    e.kind = k;
    e.id = id;
    e.delta = d;
    e.ms = ms;
    cb_input_push(&e);
}
void cb_input_tick(uint32_t ms, uint16_t hold_ms)
{
    uint32_t i;
    if (hold_ms < 250)
        hold_ms = 250;
    for (i = 0; i < CB_BUTTON_COUNT; i++)
        if ((cb_buttons & (1u << i)) && !(cb_held & (1u << i)) && ms - cb_down_ms[i] >= hold_ms) {
            cb_held |= 1u << i;
            cb_used |= 1u << i;
            cb_panel_event(CB_EV_HOLD, (uint8_t)i, 0, ms);
        }
}
void cb_input_panel(uint32_t pads, uint32_t buttons, const int16_t d[CB_ENCODER_COUNT], uint32_t ms)
{
    uint32_t i, changed = buttons ^ cb_buttons, down = buttons & changed;
    pads &= (1u << CB_PAD_COUNT) - 1u;
    buttons &= (1u << CB_BUTTON_COUNT) - 1u;
    if (down && (cb_buttons || (down & (down - 1u))))
        cb_used |= cb_buttons | down;
    /* Navigation and FX save/undo taps remain usable while a chord is held.
     * A new pad edge or a knob gesture still consumes musical mode taps. */
    uint32_t pad_taps=(1u<<CB_BTN_HOME)|(1u<<CB_BTN_GLO)|(1u<<CB_BTN_SAVE)|(1u<<CB_BTN_EDIT)|(1u<<CB_BTN_SEQ);
    /* A key or knob arriving on the OCT release sample still consumes that tap. */
    if ((pads & ~cb_pads) || (pads && buttons))
        cb_used |= (buttons | cb_buttons) & ~pad_taps;
    for (i = 0; i < CB_ENCODER_COUNT; i++)
        if (d && d[i]) cb_used |= buttons | cb_buttons;
    for (i = 0; i < CB_PAD_COUNT; i++)
        if ((pads ^ cb_pads) & (1u << i))
            cb_panel_event(pads & (1u << i) ? CB_EV_PAD_DOWN : CB_EV_PAD_UP, (uint8_t)i, 0, ms);
    for (i = 0; i < CB_BUTTON_COUNT; i++)
        if (changed & (1u << i)) {
            if (down & (1u << i)) {
                cb_down_ms[i] = ms;
                cb_held &= ~(1u << i);
                if (!cb_buttons && !(down & (down - 1u)) && (!pads || (pad_taps & (1u<<i))))
                    cb_used &= ~(1u << i);
            }
            cb_panel_event(down & (1u << i) ? CB_EV_BUTTON_DOWN : CB_EV_BUTTON_UP, (uint8_t)i, 0, ms);
            if (!(down & (1u << i)) && !(cb_used & (1u << i)) && ms - cb_down_ms[i] < 250u)
                cb_panel_event(CB_EV_TAP, (uint8_t)i, 0, ms);
        }
    for (i = 0; i < CB_ENCODER_COUNT; i++)
        if (d && d[i]) {
            cb_used |= buttons;
            cb_panel_event(CB_EV_ENCODER, (uint8_t)i, d[i], ms);
        }
    cb_pads = pads;
    cb_buttons = buttons;
    if ((buttons & ((1u << CB_BTN_OCT_MINUS) | (1u << CB_BTN_OCT_PLUS))) ==
            ((1u << CB_BTN_OCT_MINUS) | (1u << CB_BTN_OCT_PLUS)) &&
        down) {
        /* Neither half of a panic combo may later open its HOLD panel. */
        cb_held |= (1u << CB_BTN_OCT_MINUS) | (1u << CB_BTN_OCT_PLUS);
        cb_panel_event(CB_EV_PANIC, 0, 0, ms);
    }
}

void cb_input_panel_edges(uint32_t pads, uint32_t buttons, uint32_t pad_pressed, uint32_t button_pressed,
                          const int16_t detents[CB_ENCODER_COUNT], uint32_t ms)
{
    if (pad_pressed || button_pressed) {
        cb_input_panel(cb_pads & ~pad_pressed, cb_buttons & ~button_pressed, 0, ms);
        cb_input_panel(cb_pads | pad_pressed, cb_buttons | button_pressed, 0, ms);
    }
    cb_input_panel(pads, buttons, detents, ms);
}
