/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#include "render.c"
static uint8_t cb_panel_paused = 1;
static void cb_panel_poll(void)
{
    uint32_t i, buttons = 0, pressed = 0, f;
    int16_t detents[CB_ENCODER_COUNT];
    if (cb_panel_paused)
        return;
    for (i = 0; i < CB_ENCODER_COUNT; i++) {
        int32_t d = panel_enc(i);
        detents[i] = (int16_t)clamp(d, -32767, 32767);
        if(d) cb_display_input(fm1_ms);
    }
    f = irq_save();
    for (i = 0; i < CB_BUTTON_COUNT; i++) {
        if (fm1_in.buttons & (1u << panel.btn[i]))
            buttons |= 1u << i;
        if (fm1_in.pressed & (1u << panel.btn[i]))
            pressed |= 1u << i;
    }
    /* Atomic read/clear of HAL's RAM latches: its public take helpers enable
     * IRQs unconditionally and cannot be nested in this critical section. */
    if(pressed || fm1_in.notes_pressed) cb_display_input(fm1_ms);
    cb_input_panel_edges(fm1_in.notes, buttons, fm1_in.notes_pressed, pressed, detents, fm1_ms);
    fm1_in.pressed = fm1_in.released = fm1_in.notes_pressed = 0;
    irq_restore(f);
}

static void cb_panel_start(void)
{
    uint32_t i, f;
    for (i = 0; i < CB_ENCODER_COUNT; i++)
        panel_enc(i);
    f = irq_save();
    fm1_in.pressed = fm1_in.released = fm1_in.notes_pressed = 0;
    cb_input_reset();
    cb_panel_paused = 0;
    irq_restore(f);
}
