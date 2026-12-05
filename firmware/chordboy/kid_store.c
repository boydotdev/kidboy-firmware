/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#include "kid_store.h"
#include "kid_screen.h"
static void cb_put16(uint8_t *p, uint16_t n) { p[0]=(uint8_t)n; p[1]=(uint8_t)(n>>8); }
static uint16_t cb_get16(const uint8_t *p) { return (uint16_t)(p[0]+((uint16_t)p[1]<<8)); }
static void cb_put32(uint8_t *p, uint32_t n) { unsigned i; for(i=0;i<4;i++) p[i]=(uint8_t)(n>>(i*8)); }
static uint32_t cb_get32(const uint8_t *p) { return (uint32_t)cb_get16(p)|((uint32_t)cb_get16(p+2)<<16); }
static uint32_t cb_record_crc(const uint8_t *p, uint32_t n)
{
    uint32_t c=0xffffffffu, i; unsigned b;
    for(i=0;i<n;i++) { c^=p[i]; for(b=0;b<8;b++) c=(c>>1)^((c&1)?0xedb88320u:0); }
    return ~c;
}
static int cb_kid_session_valid(const cb_kid_session_t *s)
{
    return s && s->card<CB_KID_CARDS && s->sound<CB_KID_SOUNDS &&
        s->speed>=50 && s->speed<=150 && s->speed%10==0;
}
void cb_kid_session_defaults(cb_kid_session_t *s)
{
    s->card=CB_KID_SONGS; s->sound=0; s->speed=100;
}
cb_result_t cb_kid_session_encode(const cb_kid_session_t *s, uint8_t *p, uint32_t n)
{
    unsigned i;
    if(!p || n<CB_KID_RECORD_SIZE || !cb_kid_session_valid(s)) return CB_INVALID;
    for(i=0;i<CB_KID_RECORD_SIZE;i++) p[i]=0;
    p[0]='K'; p[1]='B'; p[2]='S'; p[3]='1'; p[4]=1; p[5]=0;
    cb_put16(p+6,CB_KID_RECORD_SIZE);
    p[8]=s->card; p[9]=s->sound; p[10]=s->speed;
    cb_put32(p+12,cb_record_crc(p,12));
    return CB_OK;
}
cb_result_t cb_kid_session_decode(cb_kid_session_t *out, const uint8_t *p, uint32_t n)
{
    cb_kid_session_t s;
    if(!out || !p || n!=CB_KID_RECORD_SIZE || p[0]!='K' || p[1]!='B' || p[2]!='S' || p[3]!='1' ||
       p[4]!=1 || p[5] || p[11] || cb_get16(p+6)!=n || cb_get32(p+12)!=cb_record_crc(p,12))
        return CB_INVALID;
    s.card=p[8]; s.sound=p[9]; s.speed=p[10];
    if(!cb_kid_session_valid(&s)) return CB_INVALID;
    *out=s;
    return CB_OK;
}
cb_result_t cb_kid_session_load(cb_kid_session_t *s)
{
    uint8_t p[CB_KID_RECORD_SIZE]={0};
    int n=cb_store_read(CB_STORE_KID,p,sizeof p);
    cb_result_t r=n<0?CB_UNAVAILABLE:cb_kid_session_decode(s,p,(uint32_t)n);
    if(r!=CB_OK) cb_kid_session_defaults(s);
    return r;
}
cb_result_t cb_kid_session_save(const cb_kid_session_t *s)
{
    uint8_t p[CB_KID_RECORD_SIZE];
    if(cb_kid_session_encode(s,p,sizeof p)!=CB_OK) return CB_INVALID;
    return cb_store_write(CB_STORE_KID,p,sizeof p)==0?CB_OK:CB_IO_ERROR;
}
uint8_t cb_save_due(cb_save_clock_t *c, uint32_t now, uint8_t dirty, uint8_t quiet, uint8_t guard)
{
    if(!c->started || now-c->service>250u) { c->audio=now; c->started=1; }
    c->service=now;
    if(!quiet) c->audio=now;
    return dirty && quiet && !guard && now-c->edit<0x80000000u &&
        now-c->edit>=1500u && now-c->audio>=1000u &&
        (!c->wrote || now-c->write>=2000u);
}
