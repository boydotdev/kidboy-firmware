/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#include "speech.h"
#include "kid_speech_numbers.h"
/* Pure module: no HAL, heap, flash writes, division helpers or audio voices.
 * IMA ADPCM format is Felucca sampleio.py's low-nibble-first, zero-state codec. */
/* Mark only validation/main-loop routines for size; the ISR decoder/mixer
 * retains the repository's -Os setting. JieLi clang supports minsize. */
#if defined(__clang__)
#define CB_SP_MAIN __attribute__((minsize))
#else
#define CB_SP_MAIN
#endif
static const int16_t cb_sp_steps[89] = {
    7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,
    73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,
    449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,
    2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,
    7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,
    24623,27086,29794,32767
};
static const int8_t cb_sp_adjust[8] = {-1,-1,-1,-1,2,4,6,8};
static struct {
    const uint8_t *store, *data;
    uint32_t count, pos;
    int32_t predictor, index, a, b, last, tail;
    uint8_t clips, playing, phase, ramp, pending;
} cb_sp;
static uint32_t cb_sp_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1]<<8 | (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24;
}
static CB_SP_MAIN uint32_t cb_sp_crc(const uint8_t *p, uint32_t n)
{
    uint32_t crc=~0u, i;
    while(n--) {
        crc^=*p++;
        for(i=0;i<8;i++) crc=(crc>>1)^((0u-(crc&1u))&0xEDB88320u);
    }
    return ~crc;
}
void cb_speech_unbind(void)
{
    cb_sp.store=0; cb_sp.clips=0; cb_sp.playing=0; cb_sp.ramp=0;
    cb_sp.pending=255; cb_sp.last=0;
}
static CB_SP_MAIN cb_result_t cb_sp_validate(const uint8_t *p, const uint8_t *data, uint32_t cap)
{
    uint32_t n, size, h, i, previous=0;
    if(!p || cap<4) return CB_UNAVAILABLE;
    if(cb_sp_u32(p)==~0u || !cb_sp_u32(p)) return CB_UNAVAILABLE;
    if(cap<4096 || cb_sp_u32(p)!=0x50534243u || p[4]!=1 || p[5]) return CB_INVALID;
    n=(uint32_t)p[6]|(uint32_t)p[7]<<8;
    size=cb_sp_u32(p+12); h=24+8*n;
    if(!n || n>64 || cb_sp_u32(p+8)!=11025 || cb_sp_u32(p+20) ||
       !size || size>CB_SPEECH_DATA_MAX || size>cap-4096 ||
       cb_sp_u32(p+h)!=cb_sp_crc(p,h)) return CB_INVALID;
    for(i=0;i<n;i++) {
        uint32_t off=cb_sp_u32(p+24+8*i), samples=cb_sp_u32(p+28+8*i), bytes;
        /* Avoid samples+1 overflow before converting nibbles to bytes. */
        if(samples<2 || samples>2*size) return CB_INVALID;
        bytes=(samples+1)>>1;
        if(off<previous || off>size || bytes>size-off) return CB_INVALID;
        previous=off+bytes;
    }
    if(cb_sp_crc(data,size)!=cb_sp_u32(p+16)) return CB_INVALID;
    if(size>=0x5004u && cb_sp_u32(data+0x5000)==0x504D5346u) return CB_INVALID;
    return CB_OK;
}
CB_SP_MAIN cb_result_t cb_speech_bind(const uint8_t *p, uint32_t cap)
{
    cb_result_t result;
    cb_speech_unbind();
    result=cb_sp_validate(p, p && cap>=4096?p+4096:0, cap);
    if(result==CB_OK) { cb_sp.clips=p[6]; cb_sp.store=p; }
    return result;
}
uint8_t cb_speech_ready(void) { return cb_sp.store!=0; }
uint8_t cb_speech_clips(void) { return cb_sp.clips; }
const char *cb_speech_status(void) { return cb_sp.store?"VOICES READY":"NO VOICE"; }
uint8_t cb_speech_busy(void) { return cb_sp.playing || cb_sp.ramp; }
static int32_t cb_sp_decode(void)
{
    uint32_t code=(cb_sp.data[cb_sp.pos>>1]>>(4*(cb_sp.pos&1)))&15u;
    int32_t step=cb_sp_steps[cb_sp.index], delta=step>>3;
    cb_sp.pos++;
    if(code&4) delta+=step;
    if(code&2) delta+=step>>1;
    if(code&1) delta+=step>>2;
    cb_sp.predictor+=code&8?-delta:delta;
    if(cb_sp.predictor>32767) cb_sp.predictor=32767;
    if(cb_sp.predictor< -32768) cb_sp.predictor= -32768;
    cb_sp.index+=cb_sp_adjust[code&7];
    if(cb_sp.index<0) cb_sp.index=0;
    if(cb_sp.index>88) cb_sp.index=88;
    return cb_sp.predictor;
}
static uint8_t cb_sp_builtin(uint8_t clip) { return clip>=CB_SPEECH_N11 && clip<=CB_SPEECH_N25; }
static void cb_sp_start(uint8_t clip)
{
    if(cb_sp_builtin(clip)) {
        const uint32_t *entry=cb_sp_numbers[clip-CB_SPEECH_N11];
        cb_sp.data=cb_sp_number_data+entry[0]; cb_sp.count=entry[1];
    } else {
        const uint8_t *entry=cb_sp.store+24+8*clip;
        cb_sp.data=cb_sp.store+4096+cb_sp_u32(entry);
        cb_sp.count=cb_sp_u32(entry+4);
    }
    cb_sp.pos=0;
    cb_sp.predictor=cb_sp.index=0;
    cb_sp.a=cb_sp_decode(); cb_sp.b=cb_sp_decode();
    cb_sp.phase=0; cb_sp.playing=1; cb_sp.pending=255;
}
static void cb_sp_fade(void)
{
    /* Freeze the last emitted mono sample, then reach exact zero in 64
     * frames. Unlike fading a continuing waveform this bounds the cut's
     * discontinuity by ceil(32768/64), including repeated replacements. */
    if(!cb_sp.ramp) { cb_sp.tail=cb_sp.last; cb_sp.ramp=64; }
    cb_sp.playing=0;
}
cb_result_t cb_speech_play(uint8_t clip)
{
    if(!cb_sp_builtin(clip)) {
        if(!cb_sp.store) return CB_UNAVAILABLE;
        if(clip>=cb_sp.clips) return CB_INVALID;
    }
    if(cb_speech_busy()) { cb_sp.pending=clip; cb_sp_fade(); }
    else cb_sp_start(clip);
    return CB_OK;
}
void cb_speech_stop(void)
{
    cb_sp.pending=255;
    if(cb_speech_busy()) cb_sp_fade();
}
void cb_speech_render(int32_t *out, uint32_t n, int32_t master_q12)
{
    uint32_t i; int32_t gain;
    if(!cb_speech_busy()) return;
    if(master_q12<0) master_q12=0;
    if(master_q12>4096) master_q12=4096;
    gain=(master_q12*CB_SPEECH_GAIN_Q12)>>12;
    for(i=0;i<n;i++) {
        int32_t value, mixed; uint32_t ch;
        if(cb_sp.ramp) {
            value=(cb_sp.tail*(--cb_sp.ramp))/64;
            if(!cb_sp.ramp && cb_sp.pending!=255) cb_sp_start(cb_sp.pending);
        } else if(cb_sp.playing) {
            /* Quarter-sample phase avoids the overflow of long Q16 cursors.
             * Weighted sum matches the measurement tool, including negatives. */
            value=(cb_sp.a*(4-cb_sp.phase)+cb_sp.b*cb_sp.phase)>>2;
            if(++cb_sp.phase==4) {
                cb_sp.phase=0;
                if(cb_sp.pos<cb_sp.count) { cb_sp.a=cb_sp.b; cb_sp.b=cb_sp_decode(); }
                else { cb_sp.last=value; cb_sp_fade(); }
            }
        } else break;
        cb_sp.last=value;
        value=(value*gain)>>12;
        for(ch=0;ch<2;ch++) {
            /* Master bus is Q15 and normally already clamped; saturate first
             * as well so hostile host inputs cannot overflow the addition. */
            mixed=out[2*i+ch];
            if(mixed>32767) mixed=32767;
            if(mixed< -32767) mixed= -32767;
            mixed+=value;
            out[2*i+ch]=mixed>32767?32767:mixed< -32767?-32767:mixed;
        }
    }
}
