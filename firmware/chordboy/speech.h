/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#ifndef CHORDBOY_SPEECH_H
#define CHORDBOY_SPEECH_H
#include "types.h"
enum {
    CB_SPEECH_A, CB_SPEECH_B, CB_SPEECH_C, CB_SPEECH_D, CB_SPEECH_E,
    CB_SPEECH_F, CB_SPEECH_G, CB_SPEECH_H, CB_SPEECH_I, CB_SPEECH_J,
    CB_SPEECH_K, CB_SPEECH_L, CB_SPEECH_M, CB_SPEECH_N, CB_SPEECH_O,
    CB_SPEECH_P, CB_SPEECH_Q, CB_SPEECH_R, CB_SPEECH_S, CB_SPEECH_T,
    CB_SPEECH_U, CB_SPEECH_V, CB_SPEECH_W, CB_SPEECH_X, CB_SPEECH_Y, CB_SPEECH_Z,
    CB_SPEECH_N0, CB_SPEECH_N1, CB_SPEECH_N2, CB_SPEECH_N3, CB_SPEECH_N4,
    CB_SPEECH_N5, CB_SPEECH_N6, CB_SPEECH_N7, CB_SPEECH_N8, CB_SPEECH_N9,
    CB_SPEECH_N10, CB_SPEECH_CHEER, CB_SPEECH_CLIPS,
    /* Task 2540: 11..25 are built into the app (kid_speech_numbers.h), not the
     * external bank, so they play whether or not a bank is bound. */
    CB_SPEECH_N11 = CB_SPEECH_CLIPS, CB_SPEECH_N25 = CB_SPEECH_N11 + 14, CB_SPEECH_ALL
};
#define CB_SPEECH_BASE 0xC2000u
#define CB_SPEECH_SIZE 0x1A000u
#define CB_SPEECH_DATA_MAX 102400u
#define CB_SPEECH_GAIN_Q12 3072
/* bind at boot before audio starts (or with audio stopped). Live uploads
 * validate unbound and publish under a short lock; see KID-SPEECH.md.
 * unbind with the platform lock held. Store stays immutable while bound. */
cb_result_t cb_speech_bind(const uint8_t *store, uint32_t capacity);
void cb_speech_unbind(void);
uint8_t cb_speech_ready(void);
uint8_t cb_speech_clips(void);
const char *cb_speech_status(void); /* one-line screen status */
/* play/stop at the audio control boundary or under cb_platform_lock. */
cb_result_t cb_speech_play(uint8_t clip);
void cb_speech_stop(void);
uint8_t cb_speech_busy(void);
/* n stereo frames, Q15, after master; FS = 44100. Idle is one check. */
void cb_speech_render(int32_t *out, uint32_t n, int32_t master_q12);
/* Main-loop device composition, included after backup.c. Poll every service tick. */
uint8_t cb_speech_command(uint8_t cmd, const uint8_t *p, uint32_t n);
void cb_speech_upload_poll(void);
uint8_t cb_speech_upload_busy(void);
#endif
