/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
/* Kidboy object transfer on Felucca's bounded/checksummed SysEx framing,
 * cmd 0x60 / reply 0x61 (docs/PERSISTENCE.md). The only object is the KBS1
 * session (id CB_STORE_KID); every other id is CB_INVALID, so this firmware
 * can neither read nor overwrite ChordBoy's records. No flash action in
 * USB/ISR context. A 10 s lease prevents autosave during a transfer. The
 * scratch is shared with the speech uploader's header staging. */
static uint8_t cb_transfer[1024];
static uint16_t cb_transfer_size, cb_transfer_pos;
static uint8_t cb_transfer_object, cb_transfer_write;
static uint32_t cb_transfer_crc, cb_transfer_ms;
static int ota_send_msg(uint32_t cmd, const uint8_t *body, uint32_t n);
static uint8_t cb_backup_command(uint8_t cmd, const uint8_t *p, uint32_t n)
{
    uint8_t reply[32]={CB_INVALID,0,0,0,0,0};
    uint32_t now=fm1_ms, count=0; uint16_t off=0;
    if(cmd!=0x60) return 0;
    if(n>=2) reply[1]=p[1];
    if(n<2 || (p[1]!=CB_STORE_KID && !(p[0]==4 && n==2))) goto done;
    if(cb_backup_busy && now-cb_transfer_ms>10000u) cb_backup_busy=0;
    if(p[0]==0 && n==4) {
        off=cb_get16(p+2);
        if(!off) {
            cb_kid_session_t session;
            uint32_t f=cb_platform_lock(); session=cb_session; cb_platform_unlock(f);
            cb_transfer_size=cb_kid_session_encode(&session,cb_transfer,sizeof cb_transfer)==CB_OK?
                CB_KID_RECORD_SIZE:0;
            cb_transfer_object=p[1]; cb_transfer_write=0; cb_backup_busy=1;
        }
        if(!cb_backup_busy || cb_transfer_write || cb_transfer_object!=p[1] || off>cb_transfer_size) goto done;
        count=cb_transfer_size-off; if(count>24) count=24;
        memcpy(reply+6,cb_transfer+off,count);
        cb_put16(reply+2,cb_transfer_size); cb_put16(reply+4,off);
        reply[0]=CB_OK;
    } else if(p[0]==1 && n==8) {
        uint16_t size=cb_get16(p+2);
        if(size!=CB_KID_RECORD_SIZE) goto done;
        cb_transfer_size=size; cb_transfer_pos=0; cb_transfer_object=p[1];
        cb_transfer_crc=cb_get32(p+4); cb_transfer_write=1; cb_backup_busy=1;
        reply[0]=CB_OK;
    } else if(p[0]==2 && n>4 && n<=28) {
        off=cb_get16(p+2);
        if(!cb_backup_busy || !cb_transfer_write || cb_transfer_object!=p[1] ||
           off!=cb_transfer_pos || off+n-4>cb_transfer_size) goto done;
        memcpy(cb_transfer+off,p+4,n-4); cb_transfer_pos=(uint16_t)(off+n-4); reply[0]=CB_OK;
    } else if(p[0]==3 && n==2) {
        cb_kid_session_t session;
        if(!cb_backup_busy || !cb_transfer_write || cb_transfer_object!=p[1] ||
           cb_transfer_pos!=cb_transfer_size || cb_record_crc(cb_transfer,cb_transfer_size)!=cb_transfer_crc ||
           cb_kid_session_decode(&session,cb_transfer,cb_transfer_size)!=CB_OK) goto done;
        if(!cb_platform_quiet() || cb_platform_audio_revision()!=cb_audio_seen ||
           now-cb_autosave.audio<1000u || cb_kid.pads || cb_kid.buttons || cb_kid.player.playing) {
            reply[0]=CB_BUSY; goto done;
        }
        if(cb_store_write(CB_STORE_KID,cb_transfer,cb_transfer_size)) { reply[0]=CB_IO_ERROR; goto done; }
        { uint32_t f=cb_platform_lock(); cb_restored_session=session; cb_session_restore=1; cb_platform_unlock(f); }
        cb_backup_busy=0; cb_transfer_write=0; reply[0]=CB_OK;
    } else if(p[0]==4 && n==2) { cb_backup_busy=0; cb_transfer_write=0; reply[0]=CB_OK; }
    cb_transfer_ms=now;
done:
    ota_send_msg(0x61,reply,6+count);
    return 1;
}
static void cb_backup_poll(void)
{
    if(cb_backup_busy && fm1_ms-cb_transfer_ms>10000u) cb_backup_busy=0;
}
#define FELUCCA_APP_SYSEX(cmd,p,n) cb_backup_command(cmd,p,n)
