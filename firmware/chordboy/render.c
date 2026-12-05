/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors
 * Kidboy renderer. The only raster storage is Felucca's DMA canvas.
 * Coordinates are screen-global; cv_oy clips primitives to the current strip.
 * Plain backgrounds only: every view is drawn from the snapshot alone. */
#include "art.h"
#define CB_BG RGB(10,10,15)
#define CB_PANEL RGB(18,18,26)
#define CB_RAISED RGB(34,34,46)
#define CB_BLUE RGB(74,158,255)
#define CB_WARM RGB(255,104,76)
#define CB_MINT RGB(189,244,210)
#define CB_WHITE RGB(255,255,255)
#define CB_GREY RGB(139,145,163)
#define CB_STRIP_H 32
#define CB_STRIPS 8
/* Pitch-class colours C..B (the kid glyph, key and dot colours). */
static const uint8_t cb_kid_notes[12][3]={
    {255,51,51},{255,102,34},{255,153,0},{255,204,0},{255,255,51},{51,255,51},
    {0,255,204},{51,153,255},{102,51,255},{153,51,255},{255,51,204},{255,51,153}
};
static unsigned cb_glyph(uint8_t c) { return c==0xB7?CB_FONT_DOT:c==0x85?CB_FONT_ELL:c>=32&&c<=126?c-32:'?'-32; }
static int cb_text_width(const char *s,int scale)
{
    int w=0; while(*s) { unsigned g=cb_glyph((uint8_t)*s++); w+=((CB_FONT_SPAN[g]>>3)+1)*scale; }
    return w?w-scale:0;
}
static void cb_text(int x,int y,const char *s,int scale,uint16_t ink)
{
    while(*s) {
        unsigned g=cb_glyph((uint8_t)*s++), l=CB_FONT_SPAN[g]&7, w=CB_FONT_SPAN[g]>>3,r,c;
        for(r=0;r<9;r++) for(c=0;c<w;c++)
            if(CB_FONT[g][r] & (16u>>(c+l))) cv_rect(x+(int)c*scale,y+(int)r*scale,scale,scale,ink);
        x+=(w+1)*scale;
    }
}
/* Whole-pixel fallback, then an explicit ellipsis. Never squeeze glyphs. */
static void cb_fit(int x,int y,int width,const char *s,int scale,uint16_t ink)
{
    char short_text[64]; unsigned n=0;
    while(scale>1 && cb_text_width(s,scale)>width) scale--;
    if(cb_text_width(s,scale)<=width) { cb_text(x,y,s,scale,ink);return; }
    while(s[n] && n<sizeof short_text-2) {
        short_text[n]=s[n];short_text[n+1]=(char)0x85;short_text[n+2]=0;
        if(cb_text_width(short_text,scale)>width) break;
        n++;
    }
    short_text[n]=(char)0x85;short_text[n+1]=0;
    cb_text(x,y,short_text,scale,ink);
}
static void cb_center(int x,int y,int width,const char *s,int scale,uint16_t ink)
{
    while(scale>1 && cb_text_width(s,scale)>width) scale--;
    if(cb_text_width(s,scale)>width) cb_fit(x,y,width,s,scale,ink);
    else cb_text(x+(width-cb_text_width(s,scale))/2,y,s,scale,ink);
}
static void cb_number(char *s,int n,const char *suffix)
{
    unsigned l; fmt_int(s,n);l=str_len(s);cb_text_copy(s+l,suffix,24-l);
}
static void cb_frame(int x,int y,int w,int h,uint16_t ink)
{
    cv_rect(x+2,y,w-4,1,ink);cv_rect(x,y+2,1,h-4,ink);
    cv_rect(x+w-1,y+2,1,h-4,ink);cv_rect(x+2,y+h-1,w-4,1,ink);
    cv_rect(x+1,y+1,1,1,ink);cv_rect(x+w-2,y+1,1,1,ink);
    cv_rect(x+1,y+h-2,1,1,ink);cv_rect(x+w-2,y+h-2,1,1,ink);
}
static unsigned cb_index(const uint8_t *p,unsigned k) { return k&1?p[k/2]&15:p[k/2]>>4; }
/* Read flash nibbles directly and submit horizontal colour runs to the strip.
 * Transparent index zero never overwrites the composed background. */
static void cb_sprite(int x,int y,int w,int h,int scale,const uint8_t *p,const uint16_t *pal)
{
    int row,lo=(-cv_oy-y)/scale,hi=((int)cv_h-cv_oy-y+scale-1)/scale;
    if(lo<0) lo=0;if(hi>h) hi=h;
    for(row=lo;row<hi;row++) {
        int c=0;
        while(c<w) { int start=c;unsigned ink=cb_index(p,row*w+c++);
            while(c<w && cb_index(p,row*w+c)==ink) c++;
            if(ink) cv_rect(x+start*scale,y+row*scale,(c-start)*scale,scale,pal[ink]);
        }
    }
}
static void cb_splash(void)
{
    const uint8_t *ys[]={CB_ORBIT_0_Y,CB_ORBIT_1_Y,CB_ORBIT_2_Y};
    const uint8_t *xs[]={CB_ORBIT_0_X,CB_ORBIT_1_X,CB_ORBIT_2_X};
    const int rx[]={99,86,71},ry[]={64,54,45};
    const uint16_t colours[]={CB_BLUE,CB_RAISED,CB_MINT};
    int k,x,y,g,r,c;
    /* Integer orbit curves, drawn both ways so steep edges stay connected. */
    for(k=0;k<3;k++) {
        for(x=-rx[k];x<=rx[k];x++) { y=ys[k][x<0?-x:x];cv_rect(120+x,117-y,1,2,colours[k]);cv_rect(120+x,117+y,1,2,colours[k]); }
        for(y=-ry[k];y<=ry[k];y++) { x=xs[k][y<0?-y:y];cv_rect(120-x,117+y,2,1,colours[k]);cv_rect(120+x,117+y,2,1,colours[k]); }
    }
    cv_rect(29,80,8,8,CB_WARM);cv_rect(205,139,6,6,CB_MINT);cv_rect(170,58,4,4,CB_BLUE);
    cb_sprite(73,54,CB_SPLASH_PLAYER_W,CB_SPLASH_PLAYER_H,2,CB_SPLASH_PLAYER,CB_SPLASH_PLAYER_PAL);
    /* KIDBOY: six 6x8 glyphs at 3x, 21 px pitch. */
    for(g=0;g<6;g++) for(r=0;r<8;r++) for(c=0;c<6;c++)
        if(CB_SPLASH_LOGO[g*8+r]&(32>>c)) cv_rect(58+g*21+c*3,14+r*3,3,3,CB_WHITE);
    /* Version, platform and the voice credit their licence asks for (PROVENANCE.md). */
    { const char *lines[]={CHORDBOY_VERSION,"Felucca 1.6.1 \xB7 voices elevenlabs.io"};int i;
      for(i=0;i<2;i++) { const char *s=lines[i];int xx=(240-(int)str_len(s)*6+1)/2;
        while(*s) { char ch[2]={*s++,0};cb_text(xx,i?218:201,ch,1,i?CB_MINT:CB_WHITE);xx+=6; } }
    }
}
#include "render_kid.c"
static void cb_scene(const cb_screen_t *s,unsigned splash)
{
    if(splash) {cb_splash();return;}
    cb_kid_view(s);
    if(s->toast) {
        cv_rect(10,104,220,49,CB_PANEL);cb_frame(10,104,220,49,CB_WARM);
        cb_center(19,121,202,s->message,2,CB_WHITE);
    }
}
/* Cache only the coherent state and strip fingerprints, never raster pixels.
 * Pixel hashes suppress DMA for state fields that don't affect a given strip. */
static cb_screen_t cb_draw_previous;
static uint32_t cb_strip_hash[CB_STRIPS][2];
static uint8_t cb_draw_valid,cb_draw_splash;
static uint32_t cb_notice_at;
static uint32_t cb_draw_dma_count,cb_draw_dma_bytes,cb_draw_strip_mask;
static void cb_render(const cb_screen_t *snapshot,unsigned splash,uint32_t ms,unsigned force)
{
    cb_screen_t s=*snapshot;unsigned k;int changed;
    if(!cb_draw_valid || !str_eq(s.message,cb_draw_previous.message) || s.notice_id!=cb_draw_previous.notice_id) cb_notice_at=ms;
    s.toast=s.message[0] && !str_eq(s.message,CHORDBOY_VERSION) && ms-cb_notice_at<1500u;
    s.revision=0;cb_draw_strip_mask=0;
    changed=!cb_draw_valid || memcmp(&s,&cb_draw_previous,sizeof s) || splash!=cb_draw_splash;
    if(!force && !changed) return;
    for(k=0;k<CB_STRIPS;k++) {
        unsigned i,n,h=240-k*CB_STRIP_H<CB_STRIP_H?240-k*CB_STRIP_H:CB_STRIP_H;
        uint32_t a=2166136261u,b=5381u;
        cv_begin(240,h,CB_BG);cv_oy=-(int)(k*CB_STRIP_H);
        cb_scene(&s,splash);
        n=240*h;for(i=0;i<n;i++) {a=(a^cv_px[i])*16777619u;b=((b<<5)+b)^cv_px[i];}
        if(force || !cb_draw_valid || a!=cb_strip_hash[k][0] || b!=cb_strip_hash[k][1]) {
            cv_blit(0,k*CB_STRIP_H);cb_draw_dma_count++;cb_draw_dma_bytes+=n*2;cb_draw_strip_mask|=1u<<k;
        }
        cb_strip_hash[k][0]=a;cb_strip_hash[k][1]=b;
    }
    cv_oy=0;cb_draw_previous=s;cb_draw_splash=(uint8_t)splash;cb_draw_valid=1;
}
static uint32_t cb_splash_at;
static uint8_t cb_splash_running,cb_display_started;
static void cb_display_input(uint32_t now) {(void)now;cb_splash_running=0;}
static void cb_draw(uint32_t start)
{
    cb_screen_t s;cb_app_screen(&s);
    if(start && !cb_display_started) {cb_splash_at=fm1_ms;cb_splash_running=cb_display_started=1;}
    if(cb_splash_running && fm1_ms-cb_splash_at>=1200u) cb_splash_running=0;
    cb_render(&s,cb_splash_running,fm1_ms,0);
}
