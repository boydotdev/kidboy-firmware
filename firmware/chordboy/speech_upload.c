/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
/* Device composition: after speech.c, app/sound, storage_hw and backup.c.
 * cb_transfer is the existing backup scratch, leased exclusively here.
 * Flash work is main-loop only; the HAL supplies RAM-resident flash primitives.
 * Header pages are staged/validated, then programmed in reverse order (magic
 * page last). A power cut therefore leaves empty or the verified exact bank. */
#include "speech.h"
#ifndef CB_SPEECH_UPLOAD_FLASH_OK
#define CB_SPEECH_UPLOAD_FLASH_OK() flash_ok
#endif
#ifndef CB_SPEECH_UPLOAD_XIP
#define CB_SPEECH_UPLOAD_XIP() fm1_xip_ptr(CB_SPEECH_BASE)
#endif
#ifndef CB_SPEECH_UPLOAD_ERASE
#define CB_SPEECH_UPLOAD_ERASE(off) fl_erase4k((off), &took)
#define CB_SPEECH_UPLOAD_WRITE(off,p,n) fl_write((off),(p),(n))
#endif
static struct {
    uint32_t length, crc, pos, ms;
    uint16_t header_pos, header_size;
    uint8_t active;
} cb_sp_upload;
static void cb_sp_upload_end(void)
{
    cb_sp_upload.active=0; cb_backup_busy=0;
}
void cb_speech_upload_poll(void)
{
    if(cb_sp_upload.active && fm1_ms-cb_sp_upload.ms>10000u) cb_sp_upload_end();
}
uint8_t cb_speech_upload_busy(void) { return cb_sp_upload.active; }
/* Kidboy is always the kid app: an upload needs nothing held, no song, no
 * queued input or MIDI, no update request and no session restore in flight. */
static CB_SP_MAIN uint8_t cb_sp_upload_inputs(void)
{
    return !cb_kid.pads && !cb_kid.buttons && !cb_kid.player.playing &&
        !fm1_in.notes && !fm1_in.notes_pressed && !fm1_in.buttons && !fm1_in.pressed &&
        cb_qw==cb_qr && !cb_overflow && mi_w==mi_r && !midi_in_overflow &&
        !usb.ota_req && !usb.uboot_req && !cb_session_restore;
}
static uint8_t cb_sp_upload_quiet(void)
{
    return cb_platform_quiet() && cb_sp_upload_inputs();
}
CB_SP_MAIN uint8_t cb_speech_command(uint8_t cmd, const uint8_t *p, uint32_t n)
{
    uint8_t reply[17]={CB_INVALID,255}; uint32_t length=2, took=0, flags, off, bytes;
    const uint8_t *store; uint32_t revision;
    (void)took;
    if(cmd!=0x62) return 0;
    cb_speech_upload_poll();
    if(!n || !p) goto done;
    reply[1]=p[0];
    if(p[0]==0 && n==1) {
        uint8_t valid=cb_speech_ready();
        store=CB_SPEECH_UPLOAD_XIP();
        reply[0]=CB_OK; reply[2]=cb_sp_upload.active?2:valid;
        cb_put16(reply+3,cb_speech_clips());
        cb_put32(reply+5,valid?11025u:0);
        cb_put32(reply+9,valid?cb_sp_u32(store+12):0);
        cb_put32(reply+13,valid?cb_sp_u32(store+16):0); length=17;
    } else if(p[0]==1 && n==9) {
        if(!CB_SPEECH_UPLOAD_FLASH_OK()) { reply[0]=CB_UNAVAILABLE; goto done; }
        bytes=cb_get32(p+1);
        if(!bytes || bytes>CB_SPEECH_DATA_MAX) goto done;
        /* cb_platform_quiet owns its IRQ lock; do not nest it inside ours.
         * Any note/audio activity in the gap invalidates the quiet snapshot. */
        revision=cb_platform_audio_revision();
        if(!cb_sp_upload_quiet()) { reply[0]=CB_BUSY; goto done; }
        flags=cb_platform_lock();
        if(cb_sp_upload.active || cb_backup_busy || revision!=cb_platform_audio_revision() || !cb_sp_upload_inputs()) {
            cb_platform_unlock(flags); reply[0]=CB_BUSY; goto done;
        }
        cb_backup_busy=1; cb_speech_unbind(); cb_platform_unlock(flags);
        cb_sp_upload.length=bytes; cb_sp_upload.crc=cb_get32(p+5);
        cb_sp_upload.pos=4096; cb_sp_upload.header_pos=cb_sp_upload.header_size=0;
        cb_sp_upload.active=1;
        audio_silence();
        if(CB_SPEECH_UPLOAD_ERASE(CB_SPEECH_BASE)) goto io_error;
        reply[0]=CB_OK;
    } else if(p[0]==2 && n>=6 && n<=261 && cb_sp_upload.active) {
        off=cb_get32(p+1); bytes=n-5;
        cb_put32(reply+2,off); length=6;
        if(cb_sp_upload.pos<4096+cb_sp_upload.length) {
            uint32_t remain=4096+cb_sp_upload.length-cb_sp_upload.pos;
            if(off!=cb_sp_upload.pos || bytes!=(remain>256?256:remain)) goto done;
            if(!cb_sp_upload_quiet()) { reply[0]=CB_BUSY; goto done; }
            audio_silence();
            if(!(off&4095) && CB_SPEECH_UPLOAD_ERASE(CB_SPEECH_BASE+off)) goto io_error;
            if(CB_SPEECH_UPLOAD_WRITE(CB_SPEECH_BASE+off,p+5,bytes)) goto io_error;
            cb_sp_upload.pos+=bytes;
        } else {
            uint32_t hsize=cb_sp_upload.header_size;
            if(off!=cb_sp_upload.header_pos) goto done;
            if(!off) {
                uint32_t count;
                if(bytes<28) goto done;
                count=(uint32_t)p[11]|(uint32_t)p[12]<<8;
                if(!count || count>64) goto done;
                hsize=28+8*count;
                cb_sp_upload.header_size=(uint16_t)hsize;
            }
            if(off>=hsize || bytes!=(hsize-off>256?256:hsize-off)) goto done;
            memcpy(cb_transfer+off,p+5,bytes);
            cb_sp_upload.header_pos=(uint16_t)(off+bytes);
        }
        reply[0]=CB_OK;
    } else if(p[0]==3 && n==1 && cb_sp_upload.active) {
        if(cb_sp_upload.pos!=4096+cb_sp_upload.length || !cb_sp_upload.header_size ||
           cb_sp_upload.header_pos!=cb_sp_upload.header_size) goto done;
        if(!cb_sp_upload_quiet()) { reply[0]=CB_BUSY; goto done; }
        store=CB_SPEECH_UPLOAD_XIP();
        if(cb_sp_u32(cb_transfer+12)!=cb_sp_upload.length || cb_sp_u32(cb_transfer+16)!=cb_sp_upload.crc ||
           cb_sp_validate(cb_transfer,store+4096,CB_SPEECH_SIZE)!=CB_OK) {
            cb_sp_upload_end(); goto done;
        }
        /* No header byte reaches flash until BEGIN CRC and all data validate. */
        off=(cb_sp_upload.header_size-1u)&~255u;
        for(;;) {
            bytes=cb_sp_upload.header_size-off; if(bytes>256) bytes=256;
            audio_silence();
            if(CB_SPEECH_UPLOAD_WRITE(CB_SPEECH_BASE+off,cb_transfer+off,bytes)) goto io_error;
            if(!off) break;
            off-=256;
        }
        /* Data was checked with IRQs on while unbound. Only the short publish
         * needs the control lock; no long CRC pass with audio interrupts off. */
        if(cb_sp_validate(store,store+4096,CB_SPEECH_SIZE)!=CB_OK) goto io_error;
        flags=cb_platform_lock(); cb_sp.clips=store[6]; cb_sp.store=store; cb_platform_unlock(flags);
        reply[0]=CB_OK; cb_put16(reply+2,cb_sp.clips); length=4; cb_sp_upload_end();
    } else if(p[0]==4 && n==1) {
        if(cb_sp_upload.active) cb_sp_upload_end();
        reply[0]=CB_OK;
    }
    if(cb_sp_upload.active && reply[0]==CB_OK) cb_transfer_ms=cb_sp_upload.ms=fm1_ms;
    goto done;
io_error:
    cb_sp_upload_end(); reply[0]=CB_IO_ERROR;
done:
    ota_send_msg(0x63,reply,length); return 1;
}
/* Reciprocal exclusion: backup cannot overwrite the leased header scratch.
 * Include this file last in the app SysEx composition. */
static CB_SP_MAIN uint8_t cb_speech_dispatch(uint8_t cmd, const uint8_t *p, uint32_t n)
{
    cb_speech_upload_poll();
    if(cmd==0x60 && cb_sp_upload.active) {
        uint8_t reply[6]={CB_BUSY,0,0,0,0,0};
        if(n>=2) reply[1]=p[1];
        ota_send_msg(0x61,reply,6); return 1;
    }
    return cb_speech_command(cmd,p,n) || cb_backup_command(cmd,p,n);
}
#undef FELUCCA_APP_SYSEX
#define FELUCCA_APP_SYSEX(cmd,p,n) cb_speech_dispatch(cmd,p,n)
