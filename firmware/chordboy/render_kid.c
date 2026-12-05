/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors
 * Snapshot-only Kidboy views. Included by render.c; no state or clock reads. */
static uint16_t cb_kid_color(unsigned pc)
{
    return pc<12?RGB(cb_kid_notes[pc][0],cb_kid_notes[pc][1],cb_kid_notes[pc][2]):CB_WHITE;
}
/* Kid colours are fixed RGB565, independent of Felucca's selected theme.
 * Use the shared alpha decoder with a local ramp, never the theme's mono ramp. */
static __attribute__((minsize,noinline)) void cb_kid_aa(int x,int y,const aafont_t *f,const char *text,uint16_t fg,uint16_t bg)
{
    uint16_t values[16];int32_t bounds[4];unsigned a,c;
    static const uint8_t shift[]={11,5,0},mask[]={31,63,31};
    for(a=0;a<16;a++) {
        unsigned out=0;
        for(c=0;c<3;c++) {
            int lo=(bg>>shift[c])&mask[c],hi=(fg>>shift[c])&mask[c];
            out|=(unsigned)(lo+(hi-lo)*(int)a/15)<<shift[c];
        }
        values[a]=swap16(out);
    }
    text_run(x,y,f,text,values,bounds);
}
static __attribute__((minsize,noinline)) void cb_kid_aa_in(int x,int y,int width,const aafont_t *f,const char *text,uint16_t fg,uint16_t bg)
{ cb_kid_aa(x+ink_in(f,text,width),y,f,text,fg,bg); }
static __attribute__((minsize,noinline)) void cb_kid_aa_r(int x,int y,const aafont_t *f,const char *text,uint16_t fg,uint16_t bg)
{ cb_kid_aa(x-text_w(f,text),y,f,text,fg,bg); }
static __attribute__((minsize,noinline)) void cb_kid_text(int y,const aafont_t *f,const char *text,uint16_t ink)
{ if(text[0]) cb_kid_aa_in(4,y,232,f,text,ink,CB_BG); }
static __attribute__((minsize,noinline)) void cb_kid_large(int top,const char *text,uint16_t ink)
{
    if(text[0] && text[1]=='#') {
        char root[2]={text[0],0};int32_t bounds[4];int width,x;
        text_ink(&AF_X,root,bounds);width=bounds[2]-bounds[0]+6+cb_text_width("#",10);x=(240-width)/2;
        cb_kid_aa(x-bounds[0],top-AF_X_CAP_Y,&AF_X,root,ink,CB_BG);
        cb_text(x+bounds[2]-bounds[0]+6,top+9,"#",10,ink);
    } else cb_kid_text(top-AF_X_CAP_Y,&AF_X,text,ink);
}
static __attribute__((minsize,noinline)) void cb_kid_dot(int x,int y,int size,uint16_t ink)
{
    cv_rect(x+2,y,size-4,size,ink);cv_rect(x,y+2,size,size-4,ink);
}
static __attribute__((minsize,noinline)) void cb_kid_piano(const cb_screen_t *s,int y,int h,unsigned song)
{
    int k,w=0;unsigned mask=s->kid.piano_keys;
    if(song) {
        mask=0;
        for(k=0;k<128;k++) if(s->owned_pitch_bits[k/8]&(1u<<(k%8))) {
            int n=k;while(n<53)n+=12;while(n>79)n-=12;mask|=1u<<(n-53);
        }
    }
    for(k=0;k<27;k++) {
        unsigned pc=(53u+k)%12u,black=pc==1||pc==3||pc==6||pc==8||pc==10;
        if(!black) {
            unsigned on=mask&(1u<<k);
            cv_rect(8+w*14,y,13,h,on?cb_kid_color(pc):CB_GREY);w++;
        }
    }
    w=0;
    for(k=0;k<27;k++) {
        unsigned pc=(53u+k)%12u,black=pc==1||pc==3||pc==6||pc==8||pc==10;
        if(!black) w++;
        else {
            unsigned on=mask&(1u<<k);
            cv_rect(8+w*14-4,y,8,h*24/38,on?cb_kid_color(pc):CB_PANEL);
        }
    }
}
static __attribute__((minsize,noinline)) void cb_kid_title(const char *title)
{
    char first[24],second[24];unsigned n=0,split=0;
    cb_text_copy(first,title,sizeof first);second[0]=0;
    if(text_w(&AF_M,first)>224) {
        while(first[n]) {if(first[n]==' ') {char save=first[n];first[n]=0;if(text_w(&AF_M,first)<=224)split=n;first[n]=save;}n++;}
        if(split) {cb_text_copy(second,title+split+1,sizeof second);first[split]=0;}
    }
    cb_kid_text(160,&AF_M,first,CB_WHITE);cb_kid_text(178,&AF_M,second,CB_WHITE);
}
static __attribute__((minsize,noinline)) void cb_kid_view(const cb_screen_t *s)
{
    static const char *const names[]={"SONGS","LETTERS","NUMBERS","PIANO"};
    static const uint8_t *const icons[]={CB_KID_ICON_SONGS,CB_KID_ICON_LETTERS,CB_KID_ICON_NUMBERS,CB_KID_ICON_PIANO};
    static const uint16_t *const palettes[]={CB_KID_ICON_SONGS_PAL,CB_KID_ICON_LETTERS_PAL,CB_KID_ICON_NUMBERS_PAL,CB_KID_ICON_PIANO_PAL};
    const cb_kid_screen_t *k=&s->kid;unsigned card=k->card<4?k->card:0,i;
    uint16_t ink=cb_kid_color(k->glyph_color);
    for(i=0;i<4;i++) cb_kid_dot(8+i*12,8,8,i==card?CB_WHITE:RGB(60,60,75));
    cb_kid_aa_r(232,3,&AF_M,k->sound_name,CB_MINT,CB_BG);
    if(k->card_splash || k->card==CB_KID_CARDS) {
        cb_frame(77,37,86,86,CB_BLUE);cb_sprite(80,40,40,40,2,icons[card],palettes[card]);
        cb_center(4,132,232,names[card],3,CB_WHITE);
        for(i=0;i<4;i++) cb_kid_dot(98+i*12,178,8,i==card?CB_WHITE:CB_RAISED);
    } else if(card==CB_KID_SONGS) {
        cb_sprite(82,30,38,63,2,k->playing?(k->beat&1?CB_BOB:CB_PLAY):(k->beat&1?CB_BLINK:CB_IDLE),CB_PAL);
        if(k->playing) {
            cb_kid_title(k->title);cb_kid_piano(s,196,5,1);
            cv_rect(20,206,200,6,RGB(40,40,55));cv_rect(20,206,k->progress*200u/255u,6,CB_MINT);
        } else cb_kid_text(178,&AF_M,"PRESS A KEY TO PLAY",CB_MINT);
    } else if(card==CB_KID_LETTERS) {
        cb_kid_large(42,k->glyph,ink);
        for(i=0;i<26;i++) {
            char ch[2]={(char)('A'+i),0};
            if(i==k->letter) cv_rect(3+i*9,185,9,17,ink);
            cb_kid_aa(4+i*9,188,&AF_S,ch,i==k->letter?CB_BG:CB_GREY,i==k->letter?ink:CB_BG);
        }
    } else if(card==CB_KID_NUMBERS) {
        static const uint8_t cols[]={0,2,4,5,7};cb_kid_large(29,k->glyph,CB_WHITE);
        for(i=0;i<25;i++) {
            unsigned lit=i<k->dots_lit && i<k->dots_total;
            int x=81+18*(i%5),y=128+18*(i/5);
            cb_kid_dot(x+(lit?0:4),y+(lit?0:4),lit?13:5,lit?cb_kid_color(cols[i%5]):RGB(50,50,65));
        }
    } else {
        cb_kid_large(42,k->glyph,ink);cb_kid_piano(s,176,38,0);
    }
    if(k->speed_toast) {
        char text[24];cb_number(text,k->speed*10,"%");
        cv_rect(10,104,220,49,CB_PANEL);cb_frame(10,104,220,49,CB_WARM);
        cb_kid_aa(29,119,&AF_M,"SPEED",CB_WHITE,CB_PANEL);cb_kid_aa_r(210,119,&AF_M,text,CB_MINT,CB_PANEL);
    }
}
