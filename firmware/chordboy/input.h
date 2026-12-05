/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#ifndef CHORDBOY_INPUT_H
#define CHORDBOY_INPUT_H
#include "types.h"
typedef enum { CB_INPUT_PANEL, CB_INPUT_USB, CB_INPUT_TRS } cb_input_source_t;
typedef enum { CB_EV_PAD_DOWN, CB_EV_PAD_UP, CB_EV_BUTTON_DOWN, CB_EV_BUTTON_UP,
    CB_EV_ENCODER, CB_EV_MIDI, CB_EV_CLOCK, CB_EV_PANIC, CB_EV_TAP, CB_EV_HOLD } cb_event_kind_t;
typedef enum { CB_BTN_FX, CB_BTN_SEL, CB_BTN_ENV, CB_BTN_LFO, CB_BTN_EDIT, CB_BTN_GLO,
    CB_BTN_HOME, CB_BTN_SAVE, CB_BTN_ARP, CB_BTN_SEQ, CB_BTN_PLAY, CB_BTN_REC,
    CB_BTN_OCT_MINUS, CB_BTN_OCT_PLUS, CB_BUTTON_COUNT } cb_button_t;
typedef enum { CB_ENC_SELECT, CB_ENC_ALGORITHM, CB_ENC_PRESETS, CB_ENC_K1,
    CB_ENC_K2, CB_ENC_K3, CB_ENC_K4, CB_ENCODER_COUNT } cb_encoder_t;
typedef struct {
    uint32_t ms; /* monotonic uint32; compare by unsigned subtraction across wrap */
    cb_event_kind_t kind;
    cb_input_source_t source;
    uint8_t id; /* pad/button/encoder by kind */
    int16_t delta; /* signed encoder detents; clockwise positive */
    uint8_t status, data1, data2; /* complete MIDI/clock bytes, no SysEx here */
} cb_event_t;
/* Producer enqueues whole events. Consumer drains at audio control-block boundary.
 * Overflow sets an out-of-band panic, even when the queue cannot take a release.
 * Panel translation uses Felucca's calibrated ids. This layer classifies clean taps/holds;
 * app.c decides their musical/UI actions. */
cb_result_t cb_input_push(const cb_event_t *);
uint8_t cb_input_take(cb_event_t *);
void cb_input_reset(void);
/* Called in the consumer context after calibrated panel sampling. Raw DOWN/UP
 * remain visible; TAP is strictly <250 ms. Chords/knob use suppress clean taps. */
void cb_input_panel(uint32_t pads, uint32_t buttons, const int16_t detents[CB_ENCODER_COUNT], uint32_t ms);
/* Preserve a down/up completed between main-loop samples using HAL latches. */
void cb_input_panel_edges(uint32_t pads, uint32_t buttons, uint32_t pad_pressed,
                          uint32_t button_pressed, const int16_t detents[CB_ENCODER_COUNT], uint32_t ms);
void cb_input_tick(uint32_t ms, uint16_t hold_ms);
#endif
