/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#ifdef __APPLE__
#include <libproc.h>
#include <sys/resource.h>
#endif
#define main chordboy_web_main
#include "../web/emu/chordboy_web.c"
#undef main
/* Every engine the old SELECT-wheel browser offered, first poly preset each. */
static const uint8_t CB_ENGINES[] = {0, 2, 3, ENGI_SAMPLE, 5, 6, 7, 8, ENGI_PHYS, ENGI_FM6};
static uint8_t cb_preset_step(uint8_t engine, uint8_t preset, int32_t delta)
{
    const engine_t *e = ENGINES[engine];
    uint32_t i;
    (void)preset; (void)delta;
    for (i = 0; i < e->npresets; i++) if (!e->presets[i].mono) return (uint8_t)i;
    return 0;
}

static uint32_t frames_written;
static FILE *wav;
static uint64_t energy;
static uint32_t clipped;
static void put16(uint16_t v) { fputc(v & 255, wav); fputc(v >> 8, wav); }
static void put32(uint32_t v) { put16(v & 65535); put16(v >> 16); }
static void render(uint32_t frames)
{
    int32_t out[CTL*2];
    uint32_t b, i;
    for (b=0; b<frames; b+=CTL) {
        uint32_t n=frames-b < CTL ? frames-b : CTL;
        mix_block(out,n);
        assert(voices_busy() <= NVOICE);
        for (i=0;i<2*n;i++) {
            int32_t v=out[i];
            assert(v >= -32768 && v <= 32767);
            energy += v < 0 ? -v : v;
            clipped += v == -32768 || v == 32767;
            if(wav) put16((uint16_t)v);
        }
        if(wav) frames_written += n;
    }
}
static uint32_t held(void)
{
    uint32_t i,n=0;
    for(i=0;i<NVOICE;i++) n+=trk[0].v[i].active && trk[0].v[i].gate && trk[0].v[i].stage!=4;
    return n;
}
static void reset(void)
{
    cb_platform_silence();
    cb_platform_drum_enable(0);
    render(FS*5); /* shared reverb/delay tails */
    energy=0; clipped=0;
}
static void mapping_and_lifecycle(void)
{
    static const uint8_t notes[]={45,50,63,64,75,56,36,38,42,46,39,49,0,0};
    static const uint8_t lanes[]={DV_TOM,DV_TOM,DV_TOM,DV_TOM,DV_RIM,DV_BELL,
        DV_KICK,DV_SNARE,DV_HATC,DV_HATO,DV_CLAP,DV_BELL};
    track_t initial;
    uint32_t i,j;
    cb_platform_drum_enable(0); /* Kidboy boots with the kit on; start from the muted part */
    initial=trk[1];
    assert(CB_BUTTON_COUNT==14 && sizeof cb_kid_drum_note==sizeof notes);
    assert(!strcmp(ENGINES[ENGI_DRUM]->presets[0].name,"DRUM KIT"));
    assert(cb_platform_drum_enable(2)==CB_INVALID);
    for(i=0;i<CB_BUTTON_COUNT;i++) {
        uint32_t queue=cb_midi_w;
        assert(cb_kid_drum_note[i]==notes[i]);
        assert(cb_kid_drum_velocity[i]==(i>=12 ? 0 : i==6 || i==7 || i==10 ? 110 : 96));
        cb_platform_drum(notes[i],cb_kid_drum_velocity[i]);
        assert(cb_midi_w==queue);
    }
    assert(!memcmp(&initial,&trk[1],sizeof initial));
    assert(cb_platform_drum_enable(1)==CB_OK);
    assert(trk[1].engine==ENGI_DRUM && !trk[1].p[P_MUTE] && trk[1].p[P_E0]==DK_STD);
    assert(trk[1].p[P_REV]==10 && trk[1].p[P_LEVEL]==96);
    assert(!trk[1].p[P_DIST] && !trk[1].p[P_CHOR] && !trk[1].p[P_DLY]);
    for(i=0;i<12;i++) {
        uint32_t queue=cb_midi_w;
        assert(cb_kid_drum_name[i][0] && drum_lane(notes[i])==lanes[i]);
        cb_platform_drum(notes[i],cb_kid_drum_velocity[i]);
        assert(cb_midi_w==queue); /* render itself may emit MIDI clock */
        assert(cb_platform_drum_active());
        assert(cb_platform_drum_enable(1)==CB_OK && cb_platform_drum_active());
        for(j=0;j<NVOICE;j++) if(trk[1].v[j].active) {
            assert(!trk[1].v[j].gate && trk[1].v[j].s[0]==lanes[i]);
        }
        energy=0; render(FS/2);
        assert(energy>10000);
        cb_platform_silence();
        assert(!cb_platform_drum_active());
        render(FS*4);
    }
    cb_platform_drum(0,127); cb_platform_drum(128,127); cb_platform_drum(36,0);
    assert(!cb_platform_drum_active());
    cb_platform_drum(36,255); assert(cb_platform_drum_active());
    cb_platform_drum_enable(0);
    assert(!cb_platform_drum_active() && trk[1].p[P_MUTE] && !trk[1].xp_n && !trk[1].nmono);
    assert(!memcmp(&trk[1],&initial,sizeof initial));
    for(i=0;i<NVOICE;i++) assert(!trk[1].v[i].active);
    render(FS*5); energy=0; render(FS/2); assert(energy==0);
    puts("drums: 14-button map (12 hits + 2 stops), lanes, audio, disable, local-only OK");
    /* Task 2540: the four DRUM presets are the per-card button kits. */
    {
        static const char *const kits[]={"DRUM KIT","DEEP KIT","TIGHT KIT","PERC KIT"};
        static const int16_t kitv[]={DK_STD,DK_DEEP,DK_TIGHT,DK_PERC};
        uint32_t k;
        track_t before=trk[1];
        assert(cb_platform_drum_kit(0)==CB_INVALID); /* disabled part: refused, untouched */
        assert(!memcmp(&trk[1],&before,sizeof before));
        assert(cb_platform_drum_enable(1)==CB_OK);
        assert(cb_platform_drum_kit(CB_KID_DRUM_KITS)==CB_INVALID && trk[1].p[P_E0]==DK_STD);
        for(k=0;k<CB_KID_DRUM_KITS;k++) {
            const preset_t *pr=&ENGINES[ENGI_DRUM]->presets[k];
            assert(!strcmp(pr->name,kits[k]));
            assert(cb_platform_drum_kit((uint8_t)k)==CB_OK);
            assert(trk[1].p[P_E0]==kitv[k] && trk[1].p[P_E7]==pr->e[7] && trk[1].p[P_ATK]==pr->env[0]);
            assert(trk[1].p[P_REV]==10 && trk[1].p[P_LEVEL]==96 && !trk[1].p[P_MUTE]);
            for(i=0;i<12;i++) {
                cb_platform_drum(notes[i],cb_kid_drum_velocity[i]);
                energy=0; render(FS/4); assert(energy>1000);
                cb_platform_silence(); render(FS);
            }
        }
        assert(cb_platform_drum_kit(0)==CB_OK);
        cb_platform_drum_enable(0);
        assert(!memcmp(&trk[1],&initial,sizeof initial)); /* disable restores the muted power-on part */
        puts("drums: four per-card kits load by name, keep level/reverb, every button sounds OK");
    }
}
static void stress(void)
{
    static const uint8_t notes[]={48,52,55,72,60,64,67,71};
    uint32_t e,i,k;
    for(e=0;e<sizeof CB_ENGINES;e++) {
        reset(); cb_factory(CB_ENGINES[e],cb_preset_step(CB_ENGINES[e],255,1)); render(256);
        cb_platform_drum_enable(1);
        for(i=0;i<4 && i<trk_nvoice(&trk[0]);i++) cb_platform_note(1,notes[i],100);
        {
            uint32_t want=held();
            for(k=0;k<100;k++) {
                for(i=0;i<CB_BUTTON_COUNT;i++) cb_platform_drum(cb_kid_drum_note[i],cb_kid_drum_velocity[i]);
                assert(held()==want && voices_busy()<=NVOICE);
                render(CTL);
            }
        }
        for(i=0;i<4;i++) cb_platform_note(0,notes[i],0);
        render(FS*16); /* crash's long tail must decay to Felucca's -84 dB cutoff */
        assert(!cb_platform_drum_active()); /* one-shots end without PANIC */
        cb_platform_silence(); assert(!held() && !cb_platform_drum_active());
    }
    reset(); cb_factory(0,1); render(256); cb_platform_drum_enable(1);
    for(i=0;i<8;i++) cb_platform_note(1,notes[i],100);
    cb_platform_drum(36,110);
    assert(held()==7); /* full adult chord: first drum may take one non-bass note */
    for(k=0;k<50;k++) {
        for(i=0;i<14;i++) cb_platform_drum(cb_kid_drum_note[i],cb_kid_drum_velocity[i]);
        assert(held()==7); render(CTL);
    }
    /* Part-0 engine fade retains/cancels pending notes independently of drums. */
    cb_factory(ENGI_SAMPLE,0);
    cb_platform_note(1,76,100); cb_platform_note(1,79,100); cb_platform_note(0,79,0);
    cb_platform_drum(38,110); render(256);
    assert(!trk[0].xf_on && !cb_pending_note[79]);
    assert(held()==1); /* only the uncancelled deferred note 76 */
    for(i=0;i<NVOICE;i++) assert(!trk[0].v[i].gate || trk[0].v[i].note!=79);
    cb_platform_silence();
    assert(!held() && !cb_platform_drum_active() && !cb_have_pending);
    render(FS*5); energy=0; render(FS/2); assert(!energy);
    puts("drums: all playable engines, rapid hits, priority, crossfade, PANIC OK");
}
static void lanes_and_exit(void)
{
    track_t part0;
    voice_t *v;
    reset(); cb_factory(0,1); render(256); cb_platform_note(1,60,100);
    cb_platform_drum_enable(1);
    cb_platform_drum(45,96); v=drum_reuse(&trk[1],45); assert(v);
    cb_platform_drum(63,96); assert(drum_reuse(&trk[1],63)==v && v->note==63);
    cb_platform_drum(56,96); v=drum_reuse(&trk[1],56); assert(v);
    cb_platform_drum(49,96); assert(drum_reuse(&trk[1],49)==v && v->note==49);
    cb_platform_drum(46,96); render(CTL);
    assert(drum_kit_of(&trk[1])[DV_HATO].v.live);
    cb_platform_drum(42,96); render(FS/2);
    assert(!drum_kit_of(&trk[1])[DV_HATO].v.live);
    cb_platform_drum_enable(0);
    assert(!cb_platform_drum_active() && held()==1);
    /* Enabling/disabling with no intervening DSP cannot touch part 0. */
    part0=trk[0]; cb_platform_drum_enable(1); cb_platform_drum_enable(0);
    assert(!memcmp(&part0,&trk[0],sizeof part0));
    cb_platform_drum_enable(1); cb_platform_drum(49,96); cb_app_panic();
    assert(!held() && !cb_platform_drum_active());
    cb_platform_drum(36,110); assert(cb_platform_drum_active()); /* PANIC retains kit */
    reset();
    puts("drums: lane reuse, hat choke, exit preserves part 0, app PANIC/re-hit OK");
}
static uint64_t instructions(void)
{
#ifdef __APPLE__
    struct rusage_info_v4 ri;
    if(!proc_pid_rusage(getpid(),RUSAGE_INFO_V4,(rusage_info_t *)&ri)) return ri.ri_instructions;
#endif
    return 0;
}
static double cpu(uint8_t engine,uint8_t preset,int drums)
{
    static const uint8_t notes[]={48,52,55,72,60,64,67,71};
    uint32_t i,k,nb=FS/CTL;
    uint64_t start=0;
    int32_t out[CTL*2];
    cb_platform_silence(); cb_platform_drum_enable(0);
    /* CPU only: fully discard previous part-0 tails before selecting next case. */
    memset(trk[0].v,0,sizeof trk[0].v);
    cb_factory(engine,preset); trk[0].p[P_SUS]=127;
    cb_platform_drum_enable(drums);
    for(i=0;i<(drums?4:8);i++) cb_platform_note(1,notes[i],100);
    for(k=0;k<nb+nb/2;k++) {
        if(k==nb/2) start=instructions();
        if(drums && k%64==0) {
            cb_platform_drum(36,110); cb_platform_drum(38,110);
            cb_platform_drum(42,96); cb_platform_drum(49,96);
        }
        mix_block(out,CTL);
    }
    return start ? (double)(instructions()-start)/(nb*CTL) : 0;
}
static void cpu_budget(void)
{
    uint32_t e,p; double worst=0,mixed; uint8_t we=0,wp=0;
    for(e=0;e<sizeof CB_ENGINES;e++)
        for(p=0;p<ENGINES[CB_ENGINES[e]]->npresets;p++) {
            double n=cpu(CB_ENGINES[e],p,0);
            if(n>worst) { worst=n; we=CB_ENGINES[e]; wp=p; }
        }
    mixed=cpu(ENGI_SAMPLE,0,1);
    if(!worst) { puts("CPU: instruction counter unavailable on this host; budget not checked"); return; }
    printf("CPU instructions/sample: PIANO melody+3 harmony+4 drums %.0f; worst single part %s/%s %.0f (%.1f%%)\n",
        mixed,ENGINES[we]->name,ENGINES[we]->presets[wp].name,worst,worst?100*mixed/worst:0);
    if(worst) assert(mixed<=worst);
}
static void evidence(const char *path)
{
    static const uint8_t melody[]={60,60,67,67,69,69,67,0,65,65,64,64,62,62,60,0};
    uint32_t i,j; reset();
    wav=fopen(path,"wb"); assert(wav); frames_written=0;
    fwrite("RIFF",1,4,wav); put32(0); fwrite("WAVEfmt ",1,8,wav); put32(16);
    put16(1); put16(2); put32(FS); put32(FS*4); put16(4); put16(16);
    fwrite("data",1,4,wav); put32(0);
    cb_platform_drum_enable(1);
    for(i=0;i<12;i++) { cb_platform_drum(cb_kid_drum_note[i],cb_kid_drum_velocity[i]); render(FS*3/4); }
    render(FS);
    cb_platform_silence(); cb_factory(0,1); render(256); /* SOFT PAD behind the same kit */
    for(j=0;j<2;j++) {
        if(j) { cb_platform_silence(); cb_factory(ENGI_SAMPLE,0); render(256); }
        for(i=0;i<16;i++) {
            if(i%4==0) { cb_platform_note(1,48,64); cb_platform_note(1,52,64); cb_platform_note(1,55,64); }
            if(melody[i]) cb_platform_note(1,melody[i],100);
            cb_platform_drum(i%2?38:36,110); cb_platform_drum(42,96); render(FS*3/10);
            cb_platform_drum(42,96); render(FS/5);
            if(melody[i]) cb_platform_note(0,melody[i],0);
            if(i%4==3) { cb_platform_note(0,48,0); cb_platform_note(0,52,0); cb_platform_note(0,55,0); }
            render(FS/10);
        }
    }
    cb_platform_silence(); render(FS*3);
    fseek(wav,4,SEEK_SET); put32(36+frames_written*4);
    fseek(wav,40,SEEK_SET); put32(frames_written*4);
    fclose(wav); wav=0;
    assert(energy && !clipped);
    printf("WAV %s: %u frames, zero clipped samples\n",path,frames_written);
}
int main(int argc,char **argv)
{
    web_boot(); usb.config=1;
    mapping_and_lifecycle(); stress(); lanes_and_exit();
    if(argc>1 && !strcmp(argv[1],"--cpu")) cpu_budget();
    else evidence(argc>1?argv[1]:"build/kid/drums.wav");
    return 0;
}
