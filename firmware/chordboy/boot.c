/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
/* Derived from Felucca main.c; Copyright (C) 2026 Leo Kuroshita (@kurogedelic),
 * Hügelton Instruments. */
extern uint32_t _data_start[], _data_end[], _data_load[], _bss_start[], _bss_end[];
extern uint32_t _pool_start[], _pool_end[], _rt_start[], _rt_end[], _rt_load[];
#if FELUCCA_CPU2
extern uint32_t _c1_start[], _c1_end[], _c1_load[];
#endif

/* TIMER5 outranks ALNK0, so the scan keeps its 100 us pace while a half buffer
 * renders: before, the ticks stopped for the whole render (0.7 ms idle, several
 * ms loaded), the column lit when it began stayed lit that long (a ~16 Hz
 * flicker over all LEDs, beating with the scan) and the encoders lost frames.
 * Nested in ALNK0 it only scans (GPIO + fm1_in, nothing the audio ISR touches)
 * and counts ms; USB and UART polls wait for the first tick after the render,
 * as they always did, and the time spent nested is handed to the audio ISR so
 * its load figures stay render-only. The USB audio stream cannot wait for the
 * render (one packet per 1 ms frame, a render takes up to ~5 ms): uac_service
 * also runs nested. It touches only EP4 (INDEX is set on every access) and the
 * consumer side of the audio ring, and usb_poll never runs nested, so the two
 * never interleave. */
void fm1_timer5_irq(void)
{
    static uint32_t sub, owed;
    uint32_t t0 = fm1_ticks(), usb_due = sub % 5u == 0u;
    fm1_timer5_ack();
    felucca_dbg.timer_irqs++;
    fm1_input_tick();
    { /* milliseconds from the 24 MHz TIMER4 (robust to a late tick) */
        static uint32_t last, acc;
        acc += t0 - last;
        last = t0;
        while (acc >= 1000u * FM1_TICKS_PER_US) {
            acc -= 1000u * FM1_TICKS_PER_US;
            fm1_ms++;
        }
    }
    if (usb_due)
        owed |= 1u; /* 2 kHz: all USB SIE traffic lives here */
#if FELUCCA_UART
    if (sub % 5u == 2u)
        owed |= 2u; /* 2 kHz: <= ~7 bytes per call at 31250 baud */
#endif
    if (++sub == 10u)
        sub = 0;
    if (felucca_dbg.in_audio) {
        felucca_dbg.nested++;
#if FELUCCA_UAC
        if (usb_due)
            uac_service();
#endif
        t5_nested_ticks += fm1_ticks() - t0;
        return;
    }
    if (owed & 1u)
        usb_poll();
#if FELUCCA_UART
    if (owed & 2u)
        uart_midi_poll();
#endif
    owed = 0;
}
extern void isr_timer5(void);

static void timer5_start(void) /* OSC /4 = 6 MHz, PRD 600 -> 10 kHz */
{
    fm1_timer5_start(isr_timer5, 4); /* above ALNK0 (3): the scan nests into the
                                        render (see fm1_timer5_irq) */
}

static void hexs(char *b, uint32_t v)
{
    uint32_t i;
    for (i = 0; i < 8u; i++)
        b[i] = "0123456789ABCDEF"[(v >> (28u - 4u * i)) & 15u];
    b[8] = 0;
}

static void fm1_fault(const fm1_crash_t *c)
{
    char b[12];
    uint32_t t0;
    fm1_audio_stop();
    lcd_wake_now();                   /* (MENU > SCREEN OFF: the panel on first) */
    lcd_fill(0, 0, 240, 240, 0x0000); /* fixed, outside the palettes */
    draw_text_line(0, 8, 240, &AF_M, "KIDBOY CRASH", 0xFFFF, 0x0000, 1);
    hexs(b, c->vec);
    draw_text_line(10, 40, 220, &AF_M, b, 0xFFFF, 0x0000, 0);
    hexs(b, c->pc);
    draw_text_line(10, 60, 220, &AF_M, b, 0xFFFF, 0x0000, 0);
    hexs(b, c->emu);
    draw_text_line(10, 84, 220, &AF_M, b, 0xFFFF, 0x0000, 0);
    hexs(b, c->dbg);
    draw_text_line(10, 102, 220, &AF_M, b, 0xFFFF, 0x0000, 0);
    hexs(b, c->rets);
    draw_text_line(10, 120, 220, &AF_M, b, 0xFFFF, 0x0000, 0);
    t0 = fm1_ticks();
    while ((uint32_t)(fm1_ticks() - t0) < 4000u * 1000u * FM1_TICKS_PER_US)
        ;
    fm1_reboot();
}

/* Panel calibration: the tagged "CBC" v1 record in OBJ_SETTINGS (0xFC000 /
 * 0xFD000), byte-identical to ChordBoy's, so either firmware keeps the other's
 * calibration. It is the only record the two products share. */
static void settings_save(void)
{
#if FELUCCA_FLASH
    uint8_t p[32];
    uint32_t i;
    if (!flash_ok)
        return;
    p[0] = 'C';
    p[1] = 'B';
    p[2] = 'C';
    p[3] = 1;
    for (i = 0; i < NB; i++)
        p[4 + i] = panel.btn[i];
    for (i = 0; i < NE; i++) {
        p[18 + i] = panel.enc[i];
        p[25 + i] = (uint8_t)panel.dir[i];
    }
    st_save(OBJ_SETTINGS, p, sizeof p);
#endif
}
static void cb_calibration_load(void)
{
#if FELUCCA_FLASH
    uint8_t p[32];
    uint32_t i;
    if (!flash_ok || st_load(OBJ_SETTINGS, p, sizeof p) != sizeof p || p[0] != 'C' || p[1] != 'B' ||
        p[2] != 'C' || p[3] != 1)
        return;
    panel.magic = PANEL_MAGIC;
    for (i = 0; i < NB; i++)
        panel.btn[i] = p[4 + i];
    for (i = 0; i < NE; i++) {
        panel.enc[i] = p[18 + i];
        panel.dir[i] = (int8_t)p[25 + i];
    }
    panel_init();
#endif
}
#include "calibration.c"
static void cb_enter_rescue(void)
{
    fm1_audio_stop();
    usb_detach();
    fm1_delay_ms(30);
    bootguard.pending = 0;
    fm1_enter_uboot();
}
static void fm1_main(void)
{
    uint32_t m;
#if FELUCCA_FLASH
    {
        uint32_t f = irq_save();
        flash_ok = FL_FAR(fl_jedec_ram)() == 0x856014u;
        irq_restore(f);
        if (flash_ok)
            fl_plain_window_init();
    }
    /* Kid voices: validate the CBSP store in place before audio starts. */
    if (flash_ok)
        cb_speech_bind(fm1_xip_ptr(CB_SPEECH_BASE), CB_SPEECH_SIZE);
#endif
#if FELUCCA_OTA
    if (flash_ok)
        ota_boot_cleanup();
#endif
    lcd_init();
    palette_set(UI_GREY_INDEX);
    if (felucca_dbg.magic != DBG_MAGIC) {
        memset(&felucca_dbg, 0, sizeof felucca_dbg);
        felucca_dbg.magic = DBG_MAGIC;
    }
    felucca_dbg.boots++;
    felucca_dbg.max_us = 0;
    felucca_dbg.in_audio = 0;
    felucca_dbg.prev_stage = felucca_dbg.stage;
    felucca_dbg.prev_page = felucca_dbg.page;
    felucca_dbg.prev_home = felucca_dbg.home;
    felucca_dbg.prev_frames = felucca_dbg.ui_frames;
    felucca_dbg.prev_rst = fm1_boot.p3_rst;
    fm1_input_init();
    fm1_adc_init();
    cb_calibration_load();
    panel_init();
    cb_sound_init();
    cb_app_init();
    master_boot();
    cb_draw(1);
    audio_init();
    usb_start();
#if FELUCCA_UART
    uart_midi_init();
#endif
    timer5_start();
    fm1_guard_lock_top();
    fm1_irq_enable_all();
    fm1_delay_ms(30);
    if ((fm1_in.buttons & 3u) == 3u) {
        /* Raw OCT- + OCT+ at power-on: calibration, only after a 3 s hold with a
         * countdown; a shorter hold boots normally (a toddler cannot get here). */
        uint32_t t0 = fm1_ms;
        uint8_t c;
        char hold[] = "KEEP HOLDING: CALIBRATE 3";
        while ((c = cb_kid_calibration((fm1_in.buttons & 3u) == 3u, fm1_ms - t0)) == 1) {
            hold[sizeof hold - 2] = (char)('3' - (fm1_ms - t0) / 1000u);
            draw_text_line(0, 205, 240, &AF_M, hold, 0xFFE0, 0x0841, 1);
            fm1_wdt_feed();
            fm1_delay_ms(20);
        }
        if (c == 2) {
            panel_setup();
            settings_save();
        }
        cb_draw_valid=0;
    }
    for (m = 0; m < 400; m += 10) {
        fm1_delay_ms(10);
        master_poll();
        if(fm1_in.notes || fm1_in.buttons) cb_display_input(fm1_ms);
    }
    cb_panel_start();
    for (;;) {
        uint32_t now = fm1_ms;
        fm1_wdt_feed();
        usb_retry(now);
        if (now > 30000u) {
            bootguard.pending = 0;
            bootguard.failed = 0;
        }
        master_poll();
        cb_panel_poll();
#if FELUCCA_OTA
        cb_backup_poll();
        cb_speech_upload_poll();
#endif
        cb_app_service(now);
        /* No button gesture reaches UBOOT: only the USB soft key (and the boot
         * guard's two failed boots in fm1_cstart) do. Both OCT = stop, nothing more. */
        if (usb.uboot_req)
            cb_enter_rescue();
#if FELUCCA_OTA
        ota_service();
        if (usb.ota_req) {
            usb.ota_req = 0;
            {
                cb_event_t e = {0};
                e.kind = CB_EV_PANIC;
                uint32_t f = irq_save();
                cb_input_push(&e);
                irq_restore(f);
            }
            if (flash_ok)
                ota_session();
            cb_draw_valid=0;
        }
#endif
        felucca_dbg.ui_frames++;
        cb_draw(0);
        while (fm1_ms - now < 15u) {
            cb_panel_poll();
            fm1_wdt_feed();
        }
    }
}
void fm1_cstart(void)
{
    uint32_t *s, *d, p3, src, wdt;
#if FELUCCA_CPU2
    fm1_cpu1_halt(); /* (after Jangada, X0X): a second core still running from
                      * before this reset (a watchdog, a fault, another firmware)
                      * would read the RAM cleared below */
#endif
    fm1_time_init();
    fm1_reset_reason();
    p3 = fm1_boot.p3_rst;
    src = fm1_boot.rst_src;
    wdt = fm1_boot.wdt_con;
    fm1_wdt_arm(0x0D);
    if (bootguard.magic != BOOTGUARD_MAGIC) {
        bootguard.magic = BOOTGUARD_MAGIC;
        bootguard.failed = 0;
        bootguard.pending = 0;
    }
    if (bootguard.pending)
        bootguard.failed++;
    bootguard.pending = 1;
    if (bootguard.failed >= 2u) {
        bootguard.failed = 0;
        bootguard.pending = 0;
        fm1_enter_uboot();
    }
    fm1_irq_init();
    for (d = _bss_start; d < _bss_end; d++)
        *d = 0;
    for (d = _pool_start; d < _pool_end; d++)
        *d = 0;
    for (s = _data_load, d = _data_start; d < _data_end; s++, d++)
        *d = *s;
    for (s = _rt_load, d = _rt_start; d < _rt_end; s++, d++)
        *d = *s; /* flash driver code that must run from RAM */
#if FELUCCA_CPU2
    for (s = _c1_load, d = _c1_start; d < _c1_end; s++, d++)
        *d = *s; /* the second core's waiting loop (hal/fm1_cpu1.h) */
#endif
    fm1_mailbox_clear();
    fm1_guard_enable(FM1_GUARD_STACK | FM1_GUARD_WRITE | FM1_GUARD_BUS | FM1_GUARD_PC);
    fm1_boot.p3_rst = (uint8_t)p3;
    fm1_boot.rst_src = src;
    fm1_boot.wdt_con = (uint8_t)wdt;
    fm1_main();
    for (;;)
        ;
}
