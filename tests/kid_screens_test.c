/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors
 * Actual composed Kidboy firmware + simulated LCD, rendered from snapshot fixtures. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#define CB_CUSTOM_STORE 1
#define main chordboy_capture_main
#include "../web/emu/chordboy_web.c"
#undef main
int cb_store_read(uint8_t o,void *p,uint32_t n) {(void)o;(void)p;(void)n;return -1;}
int cb_store_write(uint8_t o,const void *p,uint32_t n) {(void)o;(void)p;(void)n;return -1;}
static const char *const pitch_labels[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
static uint16_t reference[240*240];
static const char *render_dir;
static void write_ppm(const char *name)
{
    char path[512];FILE *f;unsigned i;
    if(!render_dir) return;
    snprintf(path,sizeof path,"%s/%s.ppm",render_dir,name);f=fopen(path,"wb");assert(f);
    fprintf(f,"P6\n240 240\n255\n");
    for(i=0;i<240*240;i++) {uint16_t v=swap16(host_fb[i]);uint8_t rgb[3]={(uint8_t)((v>>11)*255/31),(uint8_t)(((v>>5)&63)*255/63),(uint8_t)((v&31)*255/31)};fwrite(rgb,1,3,f);}
    fclose(f);
}
static void same_as_full(cb_screen_t *s,unsigned splash,uint32_t ms)
{
    cb_render(s,splash,ms,0);memcpy(reference,host_fb,sizeof reference);
    cb_render(s,splash,ms,1);assert(!memcmp(reference,host_fb,sizeof reference));
}

static unsigned bits_set(unsigned n) {unsigned c=0;while(n){c+=n&1u;n>>=1;}return c;}
static void kid_capture(const char *name,cb_screen_t *s,unsigned ms)
{ same_as_full(s,0,ms);write_ppm(name); }
int main(int argc,char **argv)
{
    cb_screen_t s;unsigned i,j,count,mask;char name[40];
    render_dir=argc>1?argv[1]:0;web_boot();memset(&s,0,sizeof s);
    same_as_full(&s,1,0);write_ppm("splash");
    {unsigned px,white=0;for(px=14*240;px<38*240;px++)white+=host_fb[px]==swap16(CB_WHITE);assert(white>300);} /* KIDBOY logotype */
    s.kid.glyph_color=255;s.kid.letter=255;
    cb_text_copy(s.kid.sound_name,"MUSIC BOX",12);
    for(i=0;i<4;i++) {s.kid.card=i;s.kid.card_splash=1;snprintf(name,sizeof name,"card-%u",i);kid_capture(name,&s,0);}
    s.kid.card_splash=0;s.kid.card=CB_KID_SONGS;kid_capture("songs-idle",&s,0);
    s.kid.playing=1;s.kid.progress=143;cb_text_copy(s.kid.title,"MARY HAD A LITTLE LAMB",24);
    s.owned_pitch_bits[60/8]|=1u<<(60%8);s.owned_pitch_bits[64/8]|=1u<<(64%8);s.owned_pitch_bits[67/8]|=1u<<(67%8);
    s.active=1;kid_capture("songs-playing",&s,0);s.kid.beat=1;kid_capture("songs-bob",&s,15);
    cb_text_copy(s.kid.title,"WWWWWWWWWWW WWWWWWWWWWW",24);kid_capture("songs-title-wrap",&s,15);
    cb_render(&s,0,0,1);count=cb_draw_dma_count;
    for(i=15;i<=3000;i+=15) {
        if(i%600==0)s.kid.beat++;
        cb_render(&s,0,i,0);mask=cb_draw_strip_mask;
        /* Bob rows 30..111: at most the four mascot strips, nothing between beats. */
        assert(bits_set(mask&~15u)==0);
        if(i%600)assert(!mask);
    }
    printf("kid SONG plain background: %u DMA/3s, mascot strips only PASS\n",cb_draw_dma_count-count);
    for(i=3015;i<=6015;i+=15) {
        s.kid.progress=(i/15u)&255u;if(i%600==0)s.kid.beat++;
        cb_render(&s,0,i,0);mask=cb_draw_strip_mask;
        assert(bits_set(mask&~(15u|64u))==0);assert(bits_set(mask)<=5);
        if(i%600)assert(bits_set(mask)<=1);
    }
    puts("kid SONG progressing + bob: <=5 strips per tick, progress bar 1 strip PASS");
    s.kid.playing=0;s.kid.card=CB_KID_LETTERS;
    for(i=0;i<26;i++) {s.kid.glyph[0]='A'+i;s.kid.glyph[1]=0;s.kid.letter=i;s.kid.glyph_color=i%12;
        assert(glyph_at(&AF_X,'A'+i)>=0);
        {const aag_t *g=&AF_X.g[glyph(&AF_X,'A'+i)];assert(42-AF_X_CAP_Y+g->by>=24);assert(42-AF_X_CAP_Y+g->by+g->bh<=176);assert(g->bw<=232);}
        count=cb_draw_dma_count;
        snprintf(name,sizeof name,"letter-%c",'A'+i);kid_capture(name,&s,0);assert(cb_draw_dma_count-count<=16);
        {unsigned px,found=0;for(px=24*240;px<176*240;px++)found+=swap16(host_fb[px])==cb_kid_color(s.kid.glyph_color);assert(found>100);}
        s.kid.glyph[0]='A'+(i+1)%26;count=cb_draw_dma_count;cb_render(&s,0,0,0);assert(cb_draw_dma_count-count<=8);
    }
    s.kid.card=CB_KID_NUMBERS;
    for(i=0;i<4;i++) {unsigned n=(unsigned[]){0,7,10,25}[i];fmt_int(s.kid.glyph,n);s.kid.dots_total=n;s.kid.dots_lit=n/2;
        snprintf(name,sizeof name,"number-%u",n);kid_capture(name,&s,0);
        s.kid.dots_lit=n;snprintf(name,sizeof name,"number-%u-full",n);kid_capture(name,&s,0);
    }
    s.kid.card=CB_KID_PIANO;
    for(i=0;i<12;i++) {cb_text_copy(s.kid.glyph,pitch_labels[i],3);s.kid.glyph_color=i;s.kid.piano_keys=(1u<<7)|(1u<<11)|(1u<<14);
        snprintf(name,sizeof name,"piano-%u",i);kid_capture(name,&s,0);}
    s.kid.speed=8;s.kid.speed_toast=1;kid_capture("speed",&s,0);s.kid.speed_toast=0;
    cb_text_copy(s.message,"NO VOICE",48);s.notice_id++;kid_capture("no-voice",&s,0);
    cb_render(&s,0,1600,0);s.message[0]=0;
    for(i=0;i<10;i++)assert(glyph_at(&AF_X,'0'+i)>=0);
    assert(glyph_at(&AF_L,'Z')>=0);
    for(i=0;i<128;i++)if((i>=32&&i<=126))assert(glyph_at(&AF_M,i)>=0);
    assert(cb_text_width("#",10)==50);
    s.kid.card=CB_KID_SONGS;cb_render(&s,0,0,1);
    count=cb_draw_dma_count;cb_render(&s,0,15,0);assert(count==cb_draw_dma_count);
    assert(AF_X.psh==0);assert(sizeof(cb_kid_screen_t)<=80);
    printf("kid screens PASS: snapshot %zu B, icons %zu B + palettes %zu B\n",sizeof(cb_kid_screen_t),sizeof CB_KID_ICON_SONGS*4,sizeof CB_KID_ICON_SONGS_PAL*4);
    return 0;
}
