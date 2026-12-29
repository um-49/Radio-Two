/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#include "rt_intro.h"
#include "rt_intro_assets.h"
#include <furi.h>
#include <furi_hal.h>
#include <core/event_loop_timer.h>
#include <gui/view.h>
#include <string.h>
#include <stdlib.h>

typedef struct {
    void (*splash)(Canvas*);
    bool show_splash;
    uint8_t bits[RT_INTRO_BITMAP_SIZE];
} IntroModel;
struct RtIntro {
    ViewDispatcher* vd;
    View* view;
    File* file;
    FuriEventLoopTimer* timer;
    uint32_t id,anchor,hz;
    uint16_t frame;
    uint8_t playing_pitch;
    bool held,done,registered,skipped;
    float volume;
    uint8_t packed[RT_INTRO_PACKED_MAX];
};

static void intro_draw(Canvas* c,void* model){
    IntroModel* m=model;
    if(m->show_splash){m->splash(c);return;}
    canvas_clear(c);
    canvas_draw_xbm(c,0,0,128,64,m->bits);
}
static void intro_silence(RtIntro* r){
    if(r->held){
        if(r->playing_pitch)furi_hal_speaker_stop();
        furi_hal_speaker_release();
        r->held=false;r->playing_pitch=0;
    }
}
static void intro_finish(RtIntro* r){
    if(r->timer)furi_event_loop_timer_stop(r->timer);
    intro_silence(r);
    r->done=true;
}
static bool intro_input(InputEvent* e,void* ctx){
    RtIntro* r=ctx;
    /* Consume complete input gestures so Skip doesn't also activate Home. */
    if(e->type==InputTypeShort||e->type==InputTypeLong){r->skipped=true;intro_finish(r);}
    return true;
}
static bool intro_frame(RtIntro* r,uint16_t index){
    const RtIntroFrame* f=&rt_intro_frames[index];
    if(f->len>sizeof(r->packed)||f->offset>rt_intro_frame_data_size||
        f->len>rt_intro_frame_data_size-f->offset||
        !storage_file_seek(r->file,f->offset,true)||
        storage_file_read(r->file,r->packed,f->len)!=f->len)return false;
    bool ok=false;
    with_view_model(r->view,IntroModel* m,{
        ok=rt_intro_unpack(r->packed,f->len,m->bits);
        if(!ok)m->show_splash=true;
    },true);
    if(ok)r->frame=index;
    return ok;
}
static uint32_t intro_ms(RtIntro* r){
    return (uint32_t)(((uint64_t)(furi_get_tick()-r->anchor)*1000u)/r->hz);
}
static void intro_audio(RtIntro* r,uint32_t ms){
    if(!r->held)return;
    const RtIntroNote* n=&rt_intro_notes[rt_intro_note_at(ms)];
    uint8_t pitch=n->midi;float volume=rt_intro_volume(n->velocity,ms);
    if(!pitch||volume<=0.0f){
        if(r->playing_pitch)furi_hal_speaker_stop();
        r->playing_pitch=0;r->volume=0.0f;return;
    }
    if(pitch!=r->playing_pitch){
        if(r->playing_pitch)furi_hal_speaker_stop();
        furi_hal_speaker_start(rt_intro_note_hz(pitch),volume);
        r->playing_pitch=pitch;r->volume=volume;
    }else if(volume!=r->volume){
        furi_hal_speaker_set_volume(volume);r->volume=volume;
    }
}
static void intro_update(void* ctx){
    RtIntro* r=ctx;
    if(r->done)return;
    uint32_t ms=intro_ms(r);
    if(ms>=RT_INTRO_END_MS){intro_finish(r);return;}
    // Update audio before and after SD reads so slow storage cannot cause
    // cumulative drift. Skip elapsed notes/frames instead of replaying them.
    intro_audio(r,ms);
    uint32_t next_frame=RT_INTRO_SPLASH_MS;
    if(ms<RT_INTRO_SPLASH_MS){
        uint16_t index=rt_intro_frame_at(ms);
        if(index!=r->frame&&!intro_frame(r,index)){intro_finish(r);return;}
        if(index+1u<rt_intro_frame_count)next_frame=rt_intro_frames[index+1u].ms;
    }else{
        if(r->frame!=UINT16_MAX){
            with_view_model(r->view,IntroModel* m,{m->show_splash=true;},true);
            r->frame=UINT16_MAX;
        }
        next_frame=RT_INTRO_END_MS;
    }
    ms=intro_ms(r);
    if(ms>=RT_INTRO_END_MS){intro_finish(r);return;}
    intro_audio(r,ms);
    uint32_t next=next_frame;
    if(r->held){
        uint16_t i=rt_intro_note_at(ms);
        if(i+1u<rt_intro_note_count&&rt_intro_notes[i+1u].ms<next)
            next=rt_intro_notes[i+1u].ms;
        if(ms<RT_INTRO_FADE_MS&&next>RT_INTRO_FADE_MS)next=RT_INTRO_FADE_MS;
        if(ms>=RT_INTRO_FADE_MS&&next>ms+25u)next=ms+25u;
    }
    uint32_t due=furi_ms_to_ticks(next);
    uint32_t passed=furi_get_tick()-r->anchor;
    furi_event_loop_timer_start(r->timer,due>passed?due-passed:1u);
}
RtIntro* rt_intro_start(ViewDispatcher* vd,Storage* storage,uint32_t id,
                        void (*splash)(Canvas*),bool sound){
    RtIntro* r=calloc(1,sizeof(*r));
    if(!r)return NULL;
    r->vd=vd;r->id=id;r->frame=UINT16_MAX;
    r->hz=furi_kernel_get_tick_frequency();
    if(!r->hz||!splash)goto fail;
    r->file=storage_file_alloc(storage);
    uint8_t magic[4];
    if(!r->file||!storage_file_open(r->file,APP_ASSETS_PATH("intro.rta"),FSAM_READ,FSOM_OPEN_EXISTING)||
        storage_file_size(r->file)!=rt_intro_frame_data_size||
        storage_file_read(r->file,magic,4)!=4||memcmp(magic,"RTA1",4))goto fail;
    r->view=view_alloc();
    if(!r->view)goto fail;
    view_allocate_model(r->view,ViewModelTypeLocking,sizeof(IntroModel));
    with_view_model(r->view,IntroModel* m,{m->splash=splash;m->show_splash=false;},false);
    view_set_context(r->view,r);
    view_set_draw_callback(r->view,intro_draw);
    view_set_input_callback(r->view,intro_input);
    if(!intro_frame(r,0))goto fail;
    r->timer=furi_event_loop_timer_alloc(view_dispatcher_get_event_loop(vd),intro_update,
                                        FuriEventLoopTimerTypeOnce,r);
    if(!r->timer)goto fail;
    view_dispatcher_add_view(vd,id,r->view);r->registered=true;
    if(sound)r->held=furi_hal_speaker_acquire(0);
    view_dispatcher_switch_to_view(vd,id);
    r->anchor=furi_get_tick();
    intro_update(r);
    return r;
fail:
    rt_intro_free(r);
    return NULL;
}
bool rt_intro_done(const RtIntro* intro){return intro&&intro->done;}
bool rt_intro_skipped(const RtIntro* intro){return intro&&intro->skipped;}
void rt_intro_free(RtIntro* r){
    if(!r)return;
    intro_finish(r);
    if(r->timer)furi_event_loop_timer_free(r->timer);
    if(r->registered)view_dispatcher_remove_view(r->vd,r->id);
    if(r->view)view_free(r->view);
    if(r->file){storage_file_close(r->file);storage_file_free(r->file);}
    free(r);
}
