/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef SPEECH_DSP
#define main chordboy_web_main
#include "../web/emu/chordboy_web.c"
#undef main
#else
#include "../firmware/chordboy/speech.c"
#endif
static uint8_t bank[CB_SPEECH_SIZE], original[CB_SPEECH_SIZE];
static uint32_t bank_size;
static void load_bank(void)
{
    FILE *f=fopen("assets/speech/speech.cbsp","rb"); assert(f);
    bank_size=(uint32_t)fread(bank,1,sizeof bank,f); fclose(f);
    memcpy(original,bank,sizeof bank);
}
#ifndef SPEECH_DSP
/* Minimal main-loop composition with a real NOR-shaped fake HAL. */
static uint8_t cb_transfer[1024], cb_backup_busy, cb_session_restore, quiet=1;
static uint32_t cb_transfer_ms, fm1_ms;
static struct { uint32_t pads, buttons; struct { uint8_t playing; } player; } cb_kid;
static struct { uint32_t notes,notes_pressed,buttons,pressed; } fm1_in;
static uint32_t cb_qw,cb_qr,cb_overflow,mi_w,mi_r,midi_in_overflow;
static struct { uint8_t ota_req,uboot_req; } usb;
static uint8_t response[32]; static uint32_t response_n, erases, writes, fail_write;
static uint32_t lock_depth,revision,bump_on_lock;
static uint32_t cb_platform_audio_revision(void) { return revision; }
static uint32_t cb_platform_lock(void)
{ assert(!lock_depth);lock_depth=1;if(bump_on_lock) revision++;return 0; }
static void cb_platform_unlock(uint32_t f) { (void)f;assert(lock_depth==1);lock_depth=0; }
static uint8_t cb_platform_quiet(void) { assert(!lock_depth);return quiet; }
static uint32_t cb_get32(const uint8_t *p) { return cb_sp_u32(p); }
static void cb_put16(uint8_t *p,uint32_t x) { p[0]=(uint8_t)x;p[1]=(uint8_t)(x>>8); }
static void cb_put32(uint8_t *p,uint32_t x) { cb_put16(p,x);cb_put16(p+2,x>>16); }
static void audio_silence(void) {}
static int ota_send_msg(uint32_t cmd,const uint8_t *p,uint32_t n)
{ assert(cmd==0x63 || cmd==0x61); memcpy(response,p,n);response_n=n;return 0; }
static uint8_t cb_backup_command(uint8_t cmd,const uint8_t *p,uint32_t n)
{ (void)p;(void)n;return cmd==0x60; }
static int erase(uint32_t address)
{
    uint32_t off=address-CB_SPEECH_BASE;
    assert(!(off&4095) && off+4096<=sizeof bank);
    memset(bank+off,255,4096);erases++;return 0;
}
static int program(uint32_t address,const uint8_t *p,uint32_t n)
{
    uint32_t i,off=address-CB_SPEECH_BASE;
    assert(n && n<=256 && (off&255)+n<=256 && off+n<=sizeof bank);
    if(fail_write) return -1;
    for(i=0;i<n;i++) { assert((bank[off+i]&p[i])==p[i]);bank[off+i]&=p[i]; }
    writes++;return 0;
}
#define CB_SPEECH_UPLOAD_FLASH_OK() 1
#define CB_SPEECH_UPLOAD_XIP() bank
#define CB_SPEECH_UPLOAD_ERASE(off) erase(off)
#define CB_SPEECH_UPLOAD_WRITE(off,p,n) program(off,p,n)
#include "../firmware/chordboy/speech_upload.c"
static uint8_t request(uint8_t *p,uint32_t n)
{ assert(cb_speech_command(0x62,p,n));assert(response_n>=2);return response[0]; }
static void begin(void)
{
    uint8_t p[9]={1};cb_put32(p+1,cb_sp_u32(original+12));cb_put32(p+5,cb_sp_u32(original+16));
    assert(request(p,9)==CB_OK);assert(!cb_speech_ready() && cb_backup_busy);
}
static void send_page(uint32_t off,uint32_t count)
{
    uint8_t p[261]={2};cb_put32(p+1,off);memcpy(p+5,original+off,count);
    assert(request(p,count+5)==CB_OK);
}
static void upload_data(void)
{
    uint32_t off;
    for(off=4096;off<bank_size;off+=256) send_page(off,bank_size-off>256?256:bank_size-off);
}
static void upload_header(void)
{
    uint32_t off,size=28+8*original[6];
    for(off=0;off<size;off+=256) send_page(off,size-off>256?256:size-off);
}
static void reset_header_crc(void)
{ uint32_t h=24+8*bank[6];cb_put32(bank+h,cb_sp_crc(bank,h)); }
static void test_decode(void)
{
    unsigned id;
    assert(sizeof cb_sp<=96);
    assert(cb_speech_bind(bank,bank_size)==CB_OK);
    assert(cb_speech_clips()==38 && cb_speech_ready());
    for(id=0;id<38;id++) {
        char path[80];FILE *f;int16_t *ref;uint32_t n,i;int32_t out[2];
        snprintf(path,sizeof path,"build/kid-speech/ref-%u.pcm",id);
        f=fopen(path,"rb");assert(f);n=cb_sp_u32(bank+28+8*id);
        ref=malloc(n*sizeof *ref);assert(ref);assert(fread(ref,sizeof *ref,n,f)==n);fclose(f);
        cb_sp_start((uint8_t)id);
        assert(cb_sp.a==ref[0] && cb_sp.b==ref[1]);
        for(i=2;i<n;i++) assert(cb_sp_decode()==ref[i]);
        assert(cb_sp.pos==n); /* odd final nibble is not decoded */
        cb_speech_unbind(); assert(cb_speech_bind(bank,bank_size)==CB_OK);
        assert(cb_speech_play((uint8_t)id)==CB_OK);
        for(i=0;i<4*(n-1);i++) {
            int32_t expected=(ref[i/4]*(4-(int32_t)(i&3))+ref[i/4+1]*(int32_t)(i&3))>>2;
            expected=(expected*CB_SPEECH_GAIN_Q12)>>12;
            out[0]=out[1]=0;cb_speech_render(out,1,4096);
            assert(out[0]==expected && out[1]==expected);
        }
        assert(cb_sp.pos==n && cb_sp.ramp==64);
        for(i=0;i<64;i++) { out[0]=out[1]=0;cb_speech_render(out,1,4096); }
        assert(!cb_speech_busy());free(ref);
    }
}
static void test_mixer(void)
{
    uint32_t i;int32_t out[2],old;
    assert(cb_speech_play(255)==CB_INVALID);
    cb_sp_start(0);out[0]=123;out[1]=-456;cb_speech_render(out,1,0);
    assert(out[0]==123 && out[1]==-456);
    for(i=0;i<500;i++) { out[0]=out[1]=0;cb_speech_render(out,1,4096); }
    old=cb_sp.last;assert(cb_speech_play(1)==CB_OK);
    for(i=0;i<64;i++) {
        int32_t expected=old*(63-(int32_t)i)/64;
        out[0]=out[1]=0;cb_speech_render(out,1,4096);
        assert(out[0]==((expected*CB_SPEECH_GAIN_Q12)>>12));
        if(i==12) assert(cb_speech_play(2)==CB_OK); /* latest wins; ramp not restarted */
    }
    assert(cb_sp.playing && cb_sp.pos==2 && cb_sp.data==bank+4096+cb_sp_u32(bank+24+8*2));
    cb_speech_stop();for(i=0;i<64;i++) {out[0]=out[1]=0;cb_speech_render(out,1,4096);}
    assert(!cb_speech_busy());
    cb_sp_start(0);
    for(i=0;i<100;i++) {
        int32_t left,right;
        out[0]=321;out[1]=-234;cb_speech_render(out,1,2048);
        left=out[0];right=out[1];assert(left-right==555);
    }
    cb_sp_start(0);
    for(i=0;i<2000;i++) {
        out[0]=32767;out[1]=-32767;cb_speech_render(out,1,4096);
        assert(out[0]<=32767 && out[1]>=-32767);
    }
    cb_speech_unbind();out[0]=123;out[1]=-456;cb_speech_render(out,1,4096);
    assert(out[0]==123 && out[1]==-456 && cb_speech_play(0)==CB_UNAVAILABLE);
}
static void test_invalid(void)
{
    uint32_t i;
    for(i=0;i<332;i++) { memcpy(bank,original,sizeof bank);bank[i]^=1;assert(cb_speech_bind(bank,bank_size)!=CB_OK); }
    memcpy(bank,original,sizeof bank);bank[5000]^=1;assert(cb_speech_bind(bank,bank_size)==CB_INVALID);
    memcpy(bank,original,sizeof bank);cb_put32(bank+28,~0u);reset_header_crc();assert(cb_speech_bind(bank,bank_size)==CB_INVALID);
    memcpy(bank,original,sizeof bank);cb_put32(bank+24,CB_SPEECH_DATA_MAX);reset_header_crc();assert(cb_speech_bind(bank,bank_size)==CB_INVALID);
    memcpy(bank,original,sizeof bank);assert(cb_speech_bind(bank,bank_size-1)==CB_INVALID);
    assert(cb_speech_bind(0,0)==CB_UNAVAILABLE);
    memset(bank,255,sizeof bank);assert(cb_speech_bind(bank,sizeof bank)==CB_UNAVAILABLE);
}
static void test_upload(void)
{
    uint8_t p[261]={1};uint32_t i,off,total_pages=(bank_size-4096+255)/256;
    cb_put32(p+1,cb_sp_u32(original+12));cb_put32(p+5,cb_sp_u32(original+16));
    bump_on_lock=1;assert(request(p,9)==CB_BUSY);bump_on_lock=0;
    cb_kid.player.playing=1;assert(request(p,9)==CB_BUSY);cb_kid.player.playing=0;
    cb_kid.buttons=1;assert(request(p,9)==CB_BUSY);cb_kid.buttons=0;
    cb_session_restore=1;assert(request(p,9)==CB_BUSY);cb_session_restore=0;
    quiet=0;assert(request(p,9)==CB_BUSY);quiet=1;
    cb_backup_busy=1;assert(request(p,9)==CB_BUSY);cb_backup_busy=0;
    fm1_in.buttons=1;assert(request(p,9)==CB_BUSY);fm1_in.buttons=0;
    cb_kid.pads=1;assert(request(p,9)==CB_BUSY);cb_kid.pads=0;
    cb_put32(p+1,CB_SPEECH_DATA_MAX+1);assert(request(p,9)==CB_INVALID);
    begin();p[0]=2;cb_put32(p+1,4352);assert(request(p,261)==CB_INVALID);
    assert(cb_speech_dispatch(0x60,p,2) && response[0]==CB_BUSY);
    upload_data();upload_header();assert(cb_sp_u32(bank)==~0u); /* header only staged */
    p[0]=3;assert(request(p,1)==CB_OK && cb_speech_ready());
    assert(!memcmp(bank,original,bank_size));assert(erases==1+(bank_size-4096+4095)/4096);
    assert(writes==total_pages+2);
    p[0]=0;assert(request(p,1)==CB_OK && response_n==17 && response[2]==1);
    begin();upload_data();upload_header();bank[5000]^=1;p[0]=3;
    assert(request(p,1)==CB_INVALID && !cb_speech_ready() && cb_sp_u32(bank)==~0u);
    begin();p[0]=4;assert(request(p,1)==CB_OK && !cb_backup_busy);
    begin();fm1_ms+=10001;cb_speech_upload_poll();assert(!cb_speech_upload_busy() && !cb_backup_busy);
    begin();fail_write=1;p[0]=2;cb_put32(p+1,4096);memcpy(p+5,original+4096,256);
    assert(request(p,261)==CB_IO_ERROR && !cb_speech_upload_busy());fail_write=0;
    /* Power loss at every data/header page boundary: no flash header exists.
     * Reboot bind is exercised without modifying the in-progress fake session. */
    begin();
    for(i=0;i<total_pages+2;i++) {
        assert(cb_speech_bind(bank,sizeof bank)==CB_UNAVAILABLE);
        off=i<total_pages?4096+256*i:256*(i-total_pages);
        send_page(off,i<total_pages?(bank_size-off>256?256:bank_size-off):(i==total_pages?256:76));
    }
    assert(cb_speech_bind(bank,sizeof bank)==CB_UNAVAILABLE);
    p[0]=3;assert(request(p,1)==CB_OK);
    /* Actual physical commit order: CRC/table page, then magic page. Cut
     * after every programmed byte, reboot, and accept only the exact bank. */
    memcpy(bank,original,sizeof bank);memset(bank,255,4096);
    for(i=0;i<332;i++) {
        off=i<76?256+i:i-76;
        bank[off]=original[off];
        if(i<331) assert(cb_speech_bind(bank,sizeof bank)!=CB_OK);
        else assert(cb_speech_bind(bank,sizeof bank)==CB_OK && !memcmp(bank,original,bank_size));
    }
    memcpy(bank,original,sizeof bank);
    /* Exercise the real C upload handler at both header-size extremes. */
    for(i=1;i<=64;i+=63) {
        uint32_t clip;
        memset(original,255,sizeof original);
        memcpy(original,"CBSP",4);cb_put16(original+4,1);cb_put16(original+6,i);
        cb_put32(original+8,11025);cb_put32(original+12,i);cb_put32(original+20,0);
        memset(original+4096,0,i);cb_put32(original+16,cb_sp_crc(original+4096,i));
        for(clip=0;clip<i;clip++) { cb_put32(original+24+8*clip,clip);cb_put32(original+28+8*clip,2); }
        cb_put32(original+24+8*i,cb_sp_crc(original,24+8*i));bank_size=4096+i;
        begin();upload_data();upload_header();p[0]=3;
        assert(request(p,1)==CB_OK && cb_speech_clips()==i && !memcmp(bank,original,bank_size));
    }
    load_bank();cb_speech_unbind();
}
int main(void)
{
    load_bank();test_decode();test_mixer();test_invalid();test_upload();
    puts("Kid speech: all 38 clips bit-exact, interpolation/end/ramp/master/clamp, bad stores, NOR upload/lease/power cuts PASS");
    return 0;
}
#else
int main(void)
{
    FILE *demo,*all;uint32_t id,i,n;int32_t out[CTL*2];int16_t pcm[CTL*2];
    static const uint8_t sequence[]={0,1,2,27,28,29,37};
    load_bank();assert(cb_speech_bind(bank,bank_size)==CB_OK);
    web_boot();demo=fopen("build/kid-speech/speech-demo.raw","wb");all=fopen("build/kid-speech/speech-all.raw","wb");assert(demo && all);
    for(id=0;id<38+sizeof sequence;id++) {
        uint8_t clip=id<38?(uint8_t)id:sequence[id-38];FILE *f=id<38?all:demo;
        assert(cb_speech_play(clip)==CB_OK);
        do {
            mix_block(out,CTL); /* real firmware DSP/master, then intended DAC-only observe hook */
            cb_speech_render(out,CTL,song.master_q12);
            for(i=0;i<CTL*2;i++) pcm[i]=(int16_t)out[i];
            assert(fwrite(pcm,sizeof pcm,1,f)==1);
        } while(cb_speech_busy());
        for(n=0;n<44100/4;n+=CTL) {
            mix_block(out,CTL);cb_speech_render(out,CTL,song.master_q12);
            for(i=0;i<CTL*2;i++) pcm[i]=(int16_t)out[i];
            assert(fwrite(pcm,sizeof pcm,1,f)==1);
        }
    }
    fclose(demo);fclose(all);puts("Real DSP speech-demo / speech-all rendered");return 0;
}
#endif
