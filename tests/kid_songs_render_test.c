/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors
 * Real Kidboy output ownership + Felucca DSP. No MIDI backend/device access. */
#include <assert.h>
#include <stdio.h>
#define main chordboy_host_main
#include "../web/emu/chordboy_web.c"
#undef main
static cb_kid_song_player_t kid_render_player;
static void kid_w16(FILE *f, uint32_t n) { fputc((int)(n & 255), f); fputc((int)((n>>8) & 255), f); }
static void kid_w32(FILE *f, uint32_t n) { kid_w16(f,n);kid_w16(f,n>>16); }
static FILE *kid_wav_begin(const char *path)
{
    FILE *f = fopen(path, "wb");
    assert(f);
    fwrite("RIFF", 1, 4, f); kid_w32(f,0); fwrite("WAVEfmt ",1,8,f);
    kid_w32(f,16); kid_w16(f,1); kid_w16(f,1); kid_w32(f,FS);
    kid_w32(f,FS*2);kid_w16(f,2);kid_w16(f,16);fwrite("data",1,4,f);kid_w32(f,0);
    return f;
}
static void kid_wav_end(FILE *f, uint32_t frames)
{
    assert(fseek(f,4,SEEK_SET)==0);kid_w32(f,frames*2+36);
    assert(fseek(f,40,SEEK_SET)==0);kid_w32(f,frames*2);
    assert(!ferror(f) && !fclose(f));
}
static void kid_render_frames(FILE *f, uint32_t n)
{
    uint32_t i;
    web_render(n); /* includes real mix_block/events_block and all the DSP */
    for (i=0;i<n;++i) {
        /* Native-rate mono average of the real stereo mix. */
        int32_t v = (int32_t)((host_l[i]+host_r[i])*16384.f);
        assert(v >= -32768 && v <= 32767);
        kid_w16(f,(uint16_t)v);
    }
    cb_kid_song_advance(&kid_render_player,n); /* same raw CTL cadence as seq */
}
int main(void)
{
    unsigned patch, id, i;
    cb_note_sink_t sink;
    char path[128];
    web_boot(); sink = cb_output_sink();
    assert(sizeof(cb_kid_song_t)==8);
    assert(sizeof(cb_kid_songs)+sizeof(cb_kid_song_titles)+sizeof(cb_kid_song_data)==CB_KID_SONG_TABLE_BYTES);
    printf("Song data %zu + index %zu + titles %zu = %u / 6144 B; player %zu B host\n",
        sizeof(cb_kid_song_data),sizeof(cb_kid_songs),sizeof(cb_kid_song_titles),CB_KID_SONG_TABLE_BYTES,sizeof kid_render_player);
    for (patch=0;patch<2;++patch) for (id=0;id<29;++id) {
        uint32_t frames=0, tail;
        FILE *f;
        cb_app_panic();cb_platform_silence();
        cb_factory(patch?0:4,patch?1:0);
        web_render(4096); /* patch fade/init before first attack */
        assert(!strcmp(ENGINES[trk[0].engine]->presets[trk[0].preset].name,patch?"SOFT PAD":"PIANO"));
        /* External MIDI clock selected and absent for alternating records.
         * The song keeps running from raw frames, without transport. */
        song.g[G_CLOCK] = id & 1u;
        web_render(CTL);
        cb_kid_song_init(&kid_render_player,&sink,0,24,3);
        assert(cb_kid_song_start(&kid_render_player,(uint8_t)id)==CB_OK);
        snprintf(path,sizeof path,"build/kid/songs/%02u-%s.wav",id,patch?"pad":"piano");
        f=kid_wav_begin(path);
        while (kid_render_player.playing) {
            kid_render_frames(f,CTL);frames+=CTL;
            assert(frames<FS*120u);
        }
        for (i=0;i<128;++i) assert(!cb_local_count[i]);
        for (i=0;i<sizeof cb_pad_claim;++i) assert(!((uint8_t *)cb_pad_claim)[i]);
        tail=FS;
        while (tail) { uint32_t n=tail>CTL?CTL:tail;kid_render_frames(f,n);frames+=n;tail-=n; }
        kid_wav_end(f,frames);
        printf("%02u %-23s %-5s %u frames\n",id,cb_kid_song_titles[id],patch?"PAD":"PIANO",frames);
    }
    return 0;
}
