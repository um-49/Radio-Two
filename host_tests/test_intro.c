/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <stdlib.h>
#include "../radio_two/rt_intro.c"
#include "../radio_two/rt_startup_settings.h"
static FuriEventLoopTimer* timer;
static bool held,busy,playing;
static unsigned speaker_acq,speaker_rel,note_starts,volume_changes,splash_draws;
static float last_volume;
static uint32_t now;
uint32_t furi_get_tick(void){return now;}
uint32_t furi_ms_to_ticks(uint32_t ms){return ms;}
uint32_t furi_kernel_get_tick_frequency(void){return 1000;}
FuriEventLoopTimer* furi_event_loop_timer_alloc(FuriEventLoop* l,FuriEventLoopTimerCallback cb,FuriEventLoopTimerType t,void* ctx){
    assert(l&&cb&&t==FuriEventLoopTimerTypeOnce&&!timer);
    timer=calloc(1,sizeof(*timer));assert(timer);timer->cb=cb;timer->context=ctx;return timer;
}
void furi_event_loop_timer_start(FuriEventLoopTimer* t,uint32_t n){assert(t==timer&&n);t->due=now+n;t->running=true;}
void furi_event_loop_timer_stop(FuriEventLoopTimer* t){assert(t==timer);t->running=false;}
void furi_event_loop_timer_free(FuriEventLoopTimer* t){assert(t==timer&&!t->running);free(t);timer=NULL;}
bool furi_hal_speaker_acquire(uint32_t timeout){assert(!held&&!timeout);speaker_acq++;if(busy)return false;held=true;return true;}
void furi_hal_speaker_release(void){assert(held&&!playing);held=false;speaker_rel++;}
void furi_hal_speaker_start(float hz,float vol){assert(held&&!playing&&hz>=110.f&&hz<=1050.f&&vol>0&&vol<=0.6f);playing=true;last_volume=vol;note_starts++;}
void furi_hal_speaker_stop(void){assert(held);playing=false;}
void furi_hal_speaker_set_volume(float vol){assert(held&&playing&&vol>0&&vol<=0.6f);last_volume=vol;volume_changes++;}
static void splash(Canvas* c){(void)c;splash_draws++;}
static void advance(uint32_t ms){
    uint32_t end=now+ms;
    unsigned executions=0;
    while(timer&&timer->running&&(int32_t)(timer->due-end)<=0){
        assert(++executions<30000);now=timer->due;timer->running=false;timer->cb(timer->context);
    }
    now=end;
}
static void finish(ViewDispatcher* vd,RtIntro* r){
    assert(rt_intro_done(r)&&!held&&!playing&&(!timer||!timer->running));
    view_dispatcher_switch_to_view(vd,0);rt_intro_free(r);
    assert(!timer&&!vd->views[11]&&!held&&!playing);
}
int main(void){
    FILE* f=fopen("../radio_two/intro_assets/intro.rta","rb");assert(f);
    uint8_t* bytes=malloc(rt_intro_frame_data_size);assert(bytes);
    assert(fread(bytes,1,rt_intro_frame_data_size,f)==rt_intro_frame_data_size);
    assert(fgetc(f)==EOF&&!memcmp(bytes,"RTA1",4));fclose(f);
    uint8_t buffer[RT_INTRO_BITMAP_SIZE];
    for(unsigned i=0;i<rt_intro_frame_count;i++){
        const RtIntroFrame* x=&rt_intro_frames[i];
        assert(x->offset+x->len<=rt_intro_frame_data_size);
        assert(rt_intro_unpack(bytes+x->offset,x->len,buffer));
        assert(!rt_intro_unpack(bytes+x->offset,x->len-1,buffer));
        assert(rt_intro_frame_at(x->ms)==i);
        if(i)assert(x->ms>rt_intro_frames[i-1].ms);
    }
    uint8_t bad[]={128};assert(!rt_intro_unpack(bad,1,buffer));
    for(unsigned i=0;i<rt_intro_note_count;i++){
        const RtIntroNote* n=&rt_intro_notes[i];assert(rt_intro_note_at(n->ms)==i);
        if(i)assert(n->ms>rt_intro_notes[i-1].ms);
        if(n->midi)assert(rt_intro_note_hz(n->midi)>0&&n->velocity);
    }
    assert(rt_intro_volume(100,RT_INTRO_FADE_MS)>rt_intro_volume(100,11100));
    assert(rt_intro_volume(100,RT_INTRO_END_MS)==0);
    const float gain=rt_intro_volume(127,0)/0.60f;
    assert(gain>0.7079f&&gain<0.7080f);
    assert(rt_intro_volume(127,0)>0.4247f&&rt_intro_volume(127,0)<0.4249f);
    for(unsigned i=0;i<8;i++){
        RtStartupSettings x={(i&1)!=0,(i&2)!=0,(i&4)!=0};char out[4];
        rt_startup_settings_encode(x,out);
        RtStartupSettings decoded=rt_startup_settings_decode(out);
        assert(decoded.animation==x.animation&&decoded.music==x.music&&decoded.quick_start==x.quick_start);
        assert(rt_startup_mode(decoded)==(x.quick_start?RtStartupDashboard:x.animation?RtStartupIntro:RtStartupSplash));
    }
    for(unsigned i=0;i<4;i++){
        char old[3]={(char)('0'+(i&1)),(char)('0'+((i>>1)&1)),0};
        RtStartupSettings x=rt_startup_settings_decode(old);
        assert(!x.quick_start&&x.animation==(bool)(i&1)&&x.music==(bool)(i&2));
    }
    const char* bad_settings[]={NULL,"","1","1111","x11","1x1","11x","xy"};
    for(unsigned i=0;i<sizeof(bad_settings)/sizeof(bad_settings[0]);i++){
        RtStartupSettings x=rt_startup_settings_decode(bad_settings[i]);
        assert(x.animation&&x.music&&!x.quick_start);
    }
    puts("PASS all native animation frames decode, malformed frames rejected, complete timed note table, fade, -3 dB gain, all startup choices and legacy setting migration");
    Storage storage={.asset=bytes,.asset_size=rt_intro_frame_data_size};
    ViewDispatcher vd={0};
    RtIntro* r=rt_intro_start(&vd,&storage,11,splash,true);
    assert(r&&vd.current==11&&held&&playing&&r->frame==0);
    advance(2000);assert(!rt_intro_done(r)&&note_starts>10&&r->frame==rt_intro_frame_at(2000));
    advance(RT_INTRO_SPLASH_MS-2000);assert(!rt_intro_done(r)&&((IntroModel*)r->view->model)->show_splash);
    Canvas canvas={0};r->view->draw(&canvas,r->view->model);assert(splash_draws==1);
    advance(RT_INTRO_END_MS-RT_INTRO_SPLASH_MS);assert(rt_intro_done(r)&&!rt_intro_skipped(r)&&note_starts>100&&speaker_rel==1);
    finish(&vd,r);
    // Skip gestures and direct cleanup.
    r=rt_intro_start(&vd,&storage,11,splash,true);assert(r&&held);
    InputEvent event={InputKeyOk,InputTypePress};assert(r->view->input(&event,r)&&!rt_intro_done(r));
    event.type=InputTypeShort;assert(r->view->input(&event,r)&&rt_intro_done(r)&&rt_intro_skipped(r));finish(&vd,r);
    // Mute independent of busy speaker. Both still display the entire intro.
    unsigned acquisitions=speaker_acq,notes=note_starts;
    r=rt_intro_start(&vd,&storage,11,splash,false);assert(r&&!held);
    advance(RT_INTRO_END_MS);finish(&vd,r);assert(acquisitions==speaker_acq&&notes==note_starts);
    busy=true;r=rt_intro_start(&vd,&storage,11,splash,true);assert(r&&!held);
    advance(RT_INTRO_END_MS);finish(&vd,r);assert(notes==note_starts);busy=false;
    // Missing or invalid asset and mid-animation SD read failure.
    storage.asset_fail=true;assert(!rt_intro_start(&vd,&storage,11,splash,true)&&!timer&&!held);
    storage.asset_fail=false;bytes[0]='X';assert(!rt_intro_start(&vd,&storage,11,splash,true)&&!timer&&!held);bytes[0]='R';
    r=rt_intro_start(&vd,&storage,11,splash,true);assert(r&&held);
    storage.asset_fail=true;advance(400);finish(&vd,r);storage.asset_fail=false;
    // Wraparound and late event: seek to current timestamp, do not catch up.
    now=UINT32_MAX-30;r=rt_intro_start(&vd,&storage,11,splash,true);assert(r&&held);
    advance(50);assert(!rt_intro_done(r));
    now=r->anchor+8000;timer->running=false;timer->cb(timer->context);
    assert(r->frame==rt_intro_frame_at(8000)&&!rt_intro_done(r));
    advance(RT_INTRO_END_MS-8000);finish(&vd,r);
    free(bytes);
    puts("PASS intro start, exact duration, splash transition, skip, silent/music-busy modes, SD failures, late callbacks, tick rollover, ownership and cleanup");
    return 0;
}
