/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
/* The audio control block: MIDI in, then the app on the raw block frames.
 * Kidboy ignores MIDI clock and transport; songs keep their own tempo, so they
 * never wait for an absent clock. */
static void events_block(uint32_t n)
{
    if (cb_flash_busy) return; /* Preserve input until the quiet main-loop transaction ends. */
    uint32_t i;
    if (midi_in_overflow) {
        mi_r = mi_w;
        midi_in_overflow = 0;
        cb_app_panic();
    }
    while (mi_r != mi_w) {
        uint32_t at = mi_r % MQ, p = midi_in_q[at];
        uint8_t s = (uint8_t)(p >> 8), source = midi_in_source[at];
        mi_r++;
        if (s < 0xF0)
            cb_output_midi(source, s, (uint8_t)(p >> 16) & 127, (uint8_t)(p >> 24) & 127);
    }
    song.playing = 0;
    cb_app_control(n, fm1_ms);
    for (i = 0; i < NPART; i++)
        engine_block(&trk[i]);
    cb_sound_pending();
    cb_midi_drain();
}
