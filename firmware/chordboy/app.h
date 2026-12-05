/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#ifndef CHORDBOY_APP_H
#define CHORDBOY_APP_H
#include "input.h"
#include "screen.h"
/* The audio control context owns all Kidboy state (kid.h). */
void cb_app_init(void);  /* after cb_sound_init and the speech bind, before the first draw */
void cb_app_control(uint32_t frames, uint32_t now_ms); /* bounded audio-context work, raw frames */
void cb_app_service(uint32_t now_ms); /* main-loop session persistence */
void cb_app_screen(cb_screen_t *); /* coherent snapshot for host/UI */
#endif
