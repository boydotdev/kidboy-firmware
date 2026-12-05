/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
/* Kidboy owns exactly one Felucca storage object: the KBS1 session in the
 * autosave pair (OBJ_AUTOSAVE, 0xE5000 / 0xE6000). Calibration stays the shared
 * platform record OBJ_SETTINGS/CBC (boot.c). Every other object, in particular
 * ChordBoy's project pairs 0x97000-0x9EFFF (CBKB, CBS1, CBO1, CBSQ), the bank
 * slots 0xA0000-0xBFFFF (CBUS), CBRT at 0xC0000 and the user patch banks at
 * 0xDC000, is refused here: never read, written or erased (docs/PERSISTENCE.md). */
#include "kid_store.h"
int cb_store_read(uint8_t object, void *p, uint32_t n)
{
#if !defined(CHORDBOY_HOST) && FELUCCA_FLASH
    if(!flash_ok || object!=CB_STORE_KID) return -1;
    return st_load(OBJ_AUTOSAVE,p,n);
#else
    (void)object; (void)p; (void)n; return -1;
#endif
}
int cb_store_write(uint8_t object, const void *p, uint32_t n)
{
#if !defined(CHORDBOY_HOST) && FELUCCA_FLASH
    if(!flash_ok || object!=CB_STORE_KID) return -1;
    {
        int rc; uint32_t f=irq_save();
        if (!cb_platform_quiet() || cb_platform_audio_revision()!=cb_audio_seen || cb_kid.pads ||
            cb_kid.buttons || cb_kid.player.playing || cb_qw!=cb_qr || cb_overflow || mi_w!=mi_r ||
            midi_in_overflow || usb.ota_req || usb.uboot_req || fm1_in.notes || fm1_in.notes_pressed ||
            fm1_in.buttons || fm1_in.pressed) {
            irq_restore(f); return -1;
        }
        cb_flash_busy=1;
        irq_restore(f);
        rc=st_save(OBJ_AUTOSAVE,p,n);
        f=irq_save(); cb_flash_busy=0; irq_restore(f);
        return rc;
    }
#else
    (void)object; (void)p; (void)n; return -1;
#endif
}
