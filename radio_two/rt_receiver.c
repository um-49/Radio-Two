/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#include "rt_receiver.h"
#include "rt_rx_math.h"
#include "si4713_rx.h"
#include "si4703_rx.h"
#include "rt_dual_bus.h"
#include "rt_protocol.h"
#include "rt_meter_melody.h"
#include "rt_corner_marks.h"
#include <core/event_loop_timer.h>
#include <notification/notification_messages.h>
#include <furi.h>
#include <furi_hal.h>
#include <furi_hal_resources.h>
#include <gui/modules/submenu.h>
#include <lib/subghz/devices/devices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PRESET_PATH EXT_PATH("apps_data/radio_two/rx_presets.bin")
typedef enum { SubMeter,SubScan,FmMeter,FmScan,FmAudio,NrfMeter,NrfScan,NrfInbox,SubAudio } RxMode;
typedef enum { RxWait,RxLive,RxDone,RxError } RxStatus;
typedef struct {
    uint32_t frequency; /* Hz for Sub-GHz, 10 kHz for FM */
    int16_t level;
    uint8_t plot[RT_FM_BINS];
    uint8_t mode,status,band,count,cursor,peak,volume;
    bool valid,stereo,external;
    uint8_t sound; /* 0 off, 1 activity tones, 2 raw, 3 speaker busy */
    bool raw_fm;
    int8_t tone_floor;
    uint16_t packets;
    char text[RT_NRF_TEXT_MAX+1];
    const char* error;
} RxModel;
struct RtReceiver {
    ViewDispatcher* vd;
    Storage* storage;
    Submenu* menu;Submenu* presets;View* view;
    RtMarkedMenu menu_mark;
    uint32_t menu_id,view_id,presets_id,main_id;
    RtRxListen listen;void* context;
    RtRxPresets saved;
    RxModel model;
    uint32_t sub_hz,sample_at;
    uint16_t fm_freq;
    const SubGhzDevice* dev;
    bool sub_owned,sub_initialized,sub_wait,open,sub_external,sub_dual;
    bool raw_async,raw_sound,raw_fm,speaker_held,tone_active,activity_tones,action_repeat;
    uint32_t tone_at,tone_last;
    bool tone_recent;
    uint8_t tone_volume,fm_floor,fm_rate;
    int8_t sub_floor;
    FuriEventLoopTimer* melody_timer;
    uint32_t melody_anchor;
    uint8_t melody_slot;
    bool melody_active,melody_tone;
    RtDualBus dual;
    uint8_t nrf_channel,nrf_samples,nrf_hits,nrf_history;
    uint32_t nrf_last_crc,nrf_last_at;
    bool nrf_notified;
    union {Si4713Rx fm;Si4703Rx audio;RtNrfRx nrf;} ext;
    RxMode fm_preset_target;
    uint8_t action,menu_action; /* dispatcher-owned input, one bounded action */
};
/* Submenu view context belongs to the module itself. */
static RtReceiver* receiver_instance;
static bool sub_mode(RxMode m){return m==SubMeter||m==SubScan||m==SubAudio;}
static bool nrf_mode(RxMode m){return m==NrfMeter||m==NrfScan||m==NrfInbox;}
static bool scan_mode(RxMode m){return m==SubScan||m==FmScan||m==NrfScan;}
static uint32_t nrf_frequency(unsigned ch){return 2400000000u+1000000u*ch;}
static bool elapsed(uint32_t n,uint32_t a,uint32_t ms){return n-a>=furi_ms_to_ticks(ms);}
/* Only the dispatcher takes/releases the speaker. No audio allocations,
 * interrupt-side UI operations, busy waits or extra threads. */
static void sound_release(RtReceiver* r){
    if(r->melody_active){
        furi_event_loop_timer_stop(r->melody_timer);
        r->melody_active=false;r->melody_tone=false;
    }
    if(r->speaker_held){
        furi_hal_speaker_release();
        r->speaker_held=false;
    }
    r->tone_active=false;
}
static void sound_service(RtReceiver* r,uint32_t now){
    if(r->tone_active&&elapsed(now,r->tone_at,50))sound_release(r);
}
static const float tone_volumes[]={0.32f,0.48f,0.64f};
/* User MIDI has evenly spaced notes and a deliberate trailing rest.
 * Absolute phase scheduling avoids accumulating dispatcher latency.
 * The timer executes on the same dispatcher thread that owns the speaker. */
static void melody_update(RtReceiver* r,uint32_t now){
    if(!r->melody_active)return;
    if(!r->open||r->model.mode!=SubMeter||!r->model.sound){
        sound_release(r);return;
    }
    const uint32_t step=furi_ms_to_ticks(rt_meter_step_ms);
    const uint32_t gate=furi_ms_to_ticks(rt_meter_gate_ms);
    const uint32_t cycle=step*rt_meter_note_count;
    uint32_t phase=now-r->melody_anchor;
    if(phase>=cycle){
        uint32_t rem=phase%cycle;
        r->melody_anchor+=phase-rem;phase=rem;
    }
    uint8_t slot=(uint8_t)(phase/step);
    uint32_t part=phase%step;
    if(part<gate){
        if(!r->melody_tone||slot!=r->melody_slot){
            if(r->melody_tone)furi_hal_speaker_stop();
            furi_hal_speaker_start(rt_meter_note_hz(slot),tone_volumes[r->tone_volume]);
            r->melody_tone=true;
        }
    }else if(r->melody_tone){
        furi_hal_speaker_stop();r->melody_tone=false;
    }
    r->melody_slot=slot;
    uint32_t delay=part<gate?gate-part:step-part;
    furi_event_loop_timer_start(r->melody_timer,delay?delay:1u);
}
static void melody_timer_cb(void* ctx){melody_update(ctx,furi_get_tick());}
static void melody_start(RtReceiver* r,uint32_t now){
    if(!r->open||r->model.mode!=SubMeter||!r->model.sound||r->melody_active)return;
    if(r->speaker_held||r->raw_async){r->model.sound=3;return;}
    if(!r->melody_timer){
        r->melody_timer=furi_event_loop_timer_alloc(
            view_dispatcher_get_event_loop(r->vd),melody_timer_cb,
            FuriEventLoopTimerTypeOnce,r);
    }
    if(!r->melody_timer||!furi_hal_speaker_acquire(0)){
        r->model.sound=3;return;
    }
    r->speaker_held=r->melody_active=true;r->melody_tone=false;
    r->melody_anchor=now;r->melody_slot=255;r->model.sound=1;
    melody_update(r,now);
}
static const uint16_t fm_rates[]={500,250,1000};
static bool sound_pulse_ex(RtReceiver* r,uint32_t now,unsigned hz,bool test){
    if((!r->activity_tones&&!test)||r->raw_async||r->speaker_held||
       (r->tone_recent&&!elapsed(now,r->tone_last,100)))return false;
    r->tone_recent=true;r->tone_last=now;
    if(!furi_hal_speaker_acquire(0))return false;
    r->speaker_held=r->tone_active=true;r->tone_at=now;
    furi_hal_speaker_start((float)hz,tone_volumes[r->tone_volume]);
    return true;
}
static void sound_pulse(RtReceiver* r,uint32_t now,unsigned hz){
    (void)sound_pulse_ex(r,now,hz,false);
}
void rt_receiver_packet_alert(RtReceiver* r,uint32_t now){
    if(r)sound_pulse(r,now,1450);
}
void rt_receiver_stop_alert(RtReceiver* r){
    if(r&&(r->tone_active||r->melody_active))sound_release(r);
}
static void raw_capture(bool level,uint32_t duration,void* ctx){
    /* Firmware's mirror handles the pulse. No decoding, capture or storage. */
    (void)level;(void)duration;(void)ctx;
}
static void raw_stop(RtReceiver* r){
    if(r->raw_async){
        /* Stop ISR/debug GPIO first, then remove mirror, then release. */
        subghz_devices_stop_async_rx(r->dev);
        subghz_devices_set_async_mirror_pin(r->dev,NULL);
        r->raw_async=false;
        sound_release(r);
    }
}
static void sub_stop(RtReceiver* r){
    raw_stop(r);
    if(r->sub_owned){subghz_devices_idle(r->dev);subghz_devices_sleep(r->dev);subghz_devices_end(r->dev);}
    if(r->sub_initialized)subghz_devices_deinit();
    r->dev=NULL;r->sub_owned=r->sub_initialized=r->sub_wait=false;
}
static void hw_stop(RtReceiver* r){
    sub_stop(r);sound_release(r);r->tone_recent=false;
    if(r->model.mode==FmMeter||r->model.mode==FmScan)si4713_rx_stop(&r->ext.fm);
    else if(r->model.mode==FmAudio)si4703_rx_stop(&r->ext.audio);
    else if(nrf_mode(r->model.mode))rt_nrf24_stop(&r->ext.nrf);
    rt_dual_close(&r->dual);
    memset(&r->ext,0,sizeof(r->ext));
}
static void refresh(RtReceiver* r){
    bool update=false;
    with_view_model(r->view,RxModel* m,{
        update=memcmp(m,&r->model,sizeof(*m))!=0;
        if(update)*m=r->model;
    },update);
}
static void error(RtReceiver* r,const char* message){
    hw_stop(r);r->model.status=RxError;r->model.error=message;r->model.valid=false;
}
static void close_view(void* ctx){
    RtReceiver* r=ctx;r->open=false;r->action=0;r->action_repeat=false;hw_stop(r);
}
static bool sub_tune(RtReceiver* r,uint32_t f,uint32_t now){
    if(!r->sub_owned||rt_rx_band(f)<0||!subghz_devices_is_frequency_valid(r->dev,f))return false;
    raw_stop(r);if(!r->melody_active)sound_release(r);
    subghz_devices_idle(r->dev);
    const uint32_t actual=subghz_devices_set_frequency(r->dev,f);
    if(!actual)return false;
    if(r->model.mode==SubAudio&&r->raw_sound){
        if(furi_hal_speaker_acquire(0)){
            r->speaker_held=true;
            subghz_devices_flush_rx(r->dev);
            subghz_devices_set_async_mirror_pin(r->dev,&gpio_speaker);
            subghz_devices_start_async_rx(r->dev,raw_capture,NULL);
            r->raw_async=true;r->model.sound=2;
        }else{
            r->model.sound=3;
            subghz_devices_set_rx(r->dev);
        }
    }else{
        subghz_devices_set_rx(r->dev); /* receive only */
        if(r->model.mode==SubAudio)r->model.sound=0;
    }
    r->sample_at=now;r->sub_wait=true;r->model.frequency=f;
    return true;
}
static bool sub_begin(RtReceiver* r,uint32_t f,uint32_t now){
    if(r->sub_dual&&!rt_dual_cc_hold(&r->dual))return false;
    subghz_devices_init();r->sub_initialized=true;
    r->dev=subghz_devices_get_by_name(r->sub_external?"cc1101_ext":"cc1101_int");
    if(!r->dev||(r->sub_external&&!subghz_devices_is_connect(r->dev)))return false;
    /* SDK 1.5.1 internal CC1101 has no begin callback; its API returns
       false by design. External begin allocates/checks a device. */
    bool began=subghz_devices_begin(r->dev);
    if(r->sub_external&&!began){subghz_devices_end(r->dev);return false;}
    r->sub_owned=true;
    subghz_devices_reset(r->dev);
    subghz_devices_load_preset(r->dev,
        r->model.mode==SubAudio&&r->raw_fm?
        FuriHalSubGhzPreset2FSKDev238Async:FuriHalSubGhzPresetOok650Async,NULL);
    return sub_tune(r,f,now);
}
static uint8_t level_scale(const RxModel* m){
    if(nrf_mode(m->mode))return (uint8_t)((unsigned)m->level*80u/100u);
    return sub_mode(m->mode)?rt_rx_rssi_scale(m->level):rt_rx_rnl_scale((uint8_t)m->level);
}
static void sound_level(RtReceiver* r,uint32_t now){
    RxModel* m=&r->model;
    if(m->mode==SubAudio||m->mode==NrfInbox||!m->valid)return;
    if(m->mode==SubMeter){
        /* The meter is silent unless explicitly enabled; once enabled the
           embedded MIDI loop runs independently of RSSI and tuning. */
        if(m->sound&&!r->melody_active)melody_start(r,now);
        return;
    }
    if(sub_mode(m->mode)&&m->level<r->sub_floor)return;
    if((m->mode==FmMeter||m->mode==FmScan)&&m->level<r->fm_floor)return;
    unsigned level=level_scale(m);
    if(level)sound_pulse(r,now,350u+level*15u);
}
static unsigned bins(const RxModel* m){return m->mode==SubScan?RT_SUB_BINS:m->mode==NrfScan?RT_NRF_CHANNELS:RT_FM_BINS;}
static uint32_t bin_frequency(const RxModel* m,unsigned i){
    return m->mode==SubScan?rt_rx_bin_hz(m->band,i):m->mode==NrfScan?nrf_frequency(i):rt_rx_fm_bin(i);
}
static void format_freq(char* b,size_t n,bool sub,uint32_t f){
    if(sub)snprintf(b,n,"%lu.%03lu MHz",(unsigned long)(f/1000000u),(unsigned long)((f/1000u)%1000u));
    else snprintf(b,n,"%lu.%lu MHz",(unsigned long)(f/100u),(unsigned long)((f%100u)/10u));
}
static void draw(Canvas* c,void* model){
    const RxModel* m=model;char b[40];canvas_clear(c);rt_corner_draw(c,RtMarkLock);
    canvas_set_font(c,FontPrimary);
    static const char* const names[]={"SUB-GHz METER","SUB-GHz SCAN","FM LEVEL","FM SCAN","FM AUDIO","2.4 GHz METER","2.4 GHz SCAN","2.4 GHz TEXT","SUB-GHz LISTEN"};
    canvas_draw_str(c,2,10,m->external&&m->mode!=SubAudio&&sub_mode(m->mode)?(m->mode==SubScan?"EXT CC1101 SCAN":"EXT CC1101 METER"):names[m->mode]);
    canvas_set_font(c,FontSecondary);
    const char* status=m->status==RxError?"ERR":m->status==RxWait?"WAIT":m->status==RxDone?"DONE":"RX";
    canvas_draw_str_aligned(c,126,10,AlignRight,AlignBottom,status);
    canvas_draw_line(c,0,13,127,13);
    if(m->status==RxError){
        canvas_draw_str(c,2,27,m->error?m->error:"Receiver unavailable");
        canvas_draw_str(c,2,42,"OK: retry");
        canvas_draw_str(c,10,60,"Back: exit");
        return;
    }
    if(scan_mode(m->mode)){
        const unsigned n=bins(m);
        format_freq(b,sizeof(b),sub_mode(m->mode)||nrf_mode(m->mode),m->count&&m->status==RxDone?bin_frequency(m,m->cursor):m->frequency);
        canvas_draw_str(c,2,23,b);
        if(m->count){
            snprintf(b,sizeof(b),"%u/%u",(unsigned)m->count,n);
            canvas_draw_str_aligned(c,126,23,AlignRight,AlignBottom,b);
        }
        canvas_draw_frame(c,1,26,126,22);
        for(unsigned i=0;i<m->count;i++){
            unsigned x=2+(i*123u)/(n-1u);
            unsigned h=(m->plot[i]*19u+79u)/80u;
            if(h)canvas_draw_line(c,x,46,x,47-h);
        }
        if(m->status==RxDone){
            unsigned x=2+(m->cursor*123u)/(n-1u);
            canvas_draw_line(c,x,25,x,47);
            /* Cursor starts at the strongest sampled bin; move to others. */
            canvas_draw_str(c,10,56,"L/R select  Down meter");
            canvas_draw_str(c,10,64,sub_mode(m->mode)?"OK scan  Up band":"OK scan  Back exit");
        }else{
            canvas_draw_str(c,10,56,sub_mode(m->mode)?"Coarse band sweep":m->mode==NrfScan?"RPD: 4 reads / ch":"FM: output disabled");
            canvas_draw_str(c,10,64,sub_mode(m->mode)?"Up band  Back exit":"Back: cancel");
        }
        return;
    }
    canvas_set_font(c,FontPrimary);
    if(m->mode==SubAudio)snprintf(b,sizeof(b),"%lu.%05lu MHz",(unsigned long)(m->frequency/1000000u),(unsigned long)((m->frequency%1000000u)/10u));
    else format_freq(b,sizeof(b),sub_mode(m->mode)||nrf_mode(m->mode),m->frequency);
    canvas_draw_str_aligned(c,64,27,AlignCenter,AlignBottom,b);
    canvas_set_font(c,FontSecondary);
    if(m->mode==NrfInbox){
        snprintf(b,sizeof(b),"Received: %u (no ACK)",(unsigned)m->packets);
        canvas_draw_str(c,2,39,b);
        if(m->packets){
            /* Fit first line in pixels; the remainder is at most 23 chars. */
            size_t split=strlen(m->text);
            memcpy(b,m->text,split+1);
            while(split>0&&canvas_string_width(c,b)>124u)b[--split]=0;
            canvas_draw_str(c,2,47,b);
            if(m->text[split])canvas_draw_str(c,2,55,m->text+split);
        }else canvas_draw_str(c,2,49,"Waiting for RT25 text");
        canvas_draw_str(c,10,64,"L/R tune  Back exit");
        return;
    }
    if(m->mode==SubAudio){
        snprintf(b,sizeof(b),"%s %s %s",m->external?"EXT":"INT",m->raw_fm?"FM238":"OOK650",m->sound==2?"RAW":m->sound==3?"BUSY":"MUTE");
        canvas_draw_str(c,2,37,b);
        if(m->valid){snprintf(b,sizeof(b),"RSSI: %d dBm",(int)m->level);canvas_draw_str(c,2,46,b);}
        else canvas_draw_str(c,2,46,"Waiting for signal");
        canvas_draw_str(c,10,55,"L/R tune  Up band");
        canvas_draw_str(c,10,64,"Down mod  OK sound");
        return;
    }
    if(m->valid){
        if(m->mode==NrfMeter)snprintf(b,sizeof(b),"Activity: %u%%",(unsigned)m->level);
        else if(m->mode==SubMeter)snprintf(b,sizeof(b),"RSSI: %d dBm",(int)m->level);
        else if(m->mode==FmMeter)snprintf(b,sizeof(b),"RNL: %d dBuV",(int)m->level);
        else snprintf(b,sizeof(b),"RSSI:%d  Vol:%u %s",(int)m->level,(unsigned)m->volume,m->stereo?"ST":"MO");
        canvas_draw_str(c,2,39,b);
        if(m->mode==FmMeter||m->mode==SubMeter){
            if(m->mode==SubMeter)snprintf(b,sizeof(b),"%s",m->sound==3?"BUSY":m->sound?"LOOP":"MUTE");
            else snprintf(b,sizeof(b),"%s %d",m->sound?"T":"M",(int)m->tone_floor);
            canvas_draw_str_aligned(c,126,39,AlignRight,AlignBottom,b);
        }
        canvas_draw_frame(c,2,43,124,8);
        unsigned width=level_scale(m)*120u/80u;
        if(width)canvas_draw_box(c,4,45,width,4);
    }else canvas_draw_str(c,2,39,"Waiting for measurement");
    canvas_draw_str(c,10,57,m->mode==SubMeter?"L/R tune  Up band":m->mode==FmAudio?"L/R tune  U/D volume":m->mode==FmMeter?"L/R tune  U gate":"L/R tune  RX only");
    canvas_draw_str(c,10,64,m->mode==NrfMeter?"RPD ~-64 dBm":m->mode==SubMeter||m->mode==FmMeter?"OK presets  D sound":"OK presets  Back exit");
}
static bool input(InputEvent* e,void* ctx){
    RtReceiver* r=ctx;
    if(e->key==InputKeyBack)return false;
    if(e->type==InputTypeShort||((e->key==InputKeyLeft||e->key==InputKeyRight)&&e->type==InputTypeRepeat)){
        r->action_repeat=e->type==InputTypeRepeat;r->action=(uint8_t)e->key+1u;return true;
    }
    return false;
}
static uint32_t prev_main(void* ctx){UNUSED(ctx);receiver_instance->menu_action=0;return receiver_instance->main_id;}
static uint32_t prev_menu(void* ctx){UNUSED(ctx);receiver_instance->menu_action=0;return receiver_instance->menu_id;}
static void menu_pick(void* ctx,uint32_t idx){((RtReceiver*)ctx)->menu_action=(uint8_t)(idx+1);}
static void preset_pick(void* ctx,uint32_t idx){((RtReceiver*)ctx)->menu_action=(uint8_t)(20+idx);}
static void open_mode(RtReceiver* r,RxMode mode,uint32_t now){
    bool already_open=r->open;
    bool meter_sound=already_open&&r->model.mode==SubMeter&&r->model.sound;
    hw_stop(r);memset(&r->model,0,sizeof(r->model));r->model.mode=mode;r->model.status=RxWait;r->model.sound=mode==SubMeter?meter_sound:r->activity_tones;r->model.raw_fm=r->raw_fm;r->open=true;
    r->model.tone_floor=sub_mode(mode)?r->sub_floor:(int8_t)r->fm_floor;r->sample_at=now;
    if(sub_mode(mode)){
        int band=rt_rx_band(r->sub_hz);r->model.band=band<0?1:(uint8_t)band;r->model.external=r->sub_external;
        r->model.frequency=mode==SubScan?rt_rx_bin_hz(r->model.band,0):r->sub_hz;
        if(!sub_begin(r,r->model.frequency,now))error(r,r->sub_dual?"Dual radio check failed":r->sub_external?"Ext CC1101 not found":"Internal RX unavailable");
    }else if(nrf_mode(mode)){
        r->nrf_samples=r->nrf_hits=r->nrf_history=0;r->nrf_notified=false;
        const uint8_t ch=mode==NrfScan?0:r->nrf_channel;
        r->model.frequency=nrf_frequency(ch);
        RtNrfIo io;
        if(!rt_dual_nrf_open(&r->dual,&io))error(r,"Dual CC1101 check");
        else if(!rt_nrf24_begin(&r->ext.nrf,&io,mode==NrfInbox?NrfPacket:NrfEnergy,ch,now))error(r,rt_nrf24_error(r->ext.nrf.error));
    }else{
        r->model.frequency=mode==FmScan?8810u:r->fm_freq;
        bool ok=mode==FmAudio?si4703_rx_begin(&r->ext.audio,(uint16_t)r->model.frequency,now):si4713_rx_begin(&r->ext.fm,(uint16_t)r->model.frequency,now);
        if(!ok)error(r,"FM RX unavailable");
    }
    refresh(r);
    if(!already_open)view_dispatcher_switch_to_view(r->vd,r->view_id);
}
static void load_presets(RtReceiver* r){
    rt_rx_presets_default(&r->saved);
    uint8_t b[RT_RX_PRESET_BYTES];File* f=storage_file_alloc(r->storage);
    if(storage_file_open(f,PRESET_PATH,FSAM_READ,FSOM_OPEN_EXISTING)&&storage_file_size(f)==sizeof(b)&&storage_file_read(f,b,sizeof(b))==sizeof(b))rt_rx_presets_decode(&r->saved,b,sizeof(b));
    storage_file_close(f);storage_file_free(f);
}
static bool save_presets(RtReceiver* r){
    uint8_t b[RT_RX_PRESET_BYTES];rt_rx_presets_encode(&r->saved,b);
    storage_common_mkdir(r->storage,EXT_PATH("apps_data/radio_two"));
    File* f=storage_file_alloc(r->storage);
    bool ok=storage_file_open(f,PRESET_PATH,FSAM_WRITE,FSOM_CREATE_ALWAYS)&&storage_file_write(f,b,sizeof(b))==sizeof(b)&&storage_file_sync(f);
    ok=storage_file_close(f)&&ok;storage_file_free(f);return ok;
}
static void show_presets(RtReceiver* r,const char* message){
    submenu_reset(r->presets);submenu_set_header(r->presets,message);
    for(unsigned i=0;i<RT_RX_SLOTS;i++){
        char b[36];snprintf(b,sizeof(b),"Sub %u: %lu.%03lu",(unsigned)i+1,(unsigned long)(r->saved.sub[i]/1000000u),(unsigned long)((r->saved.sub[i]/1000u)%1000u));
        submenu_add_item(r->presets,b,i,preset_pick,r);
        snprintf(b,sizeof(b),"Save Sub %u",(unsigned)i+1);submenu_add_item(r->presets,b,3+i,preset_pick,r);
    }
    for(unsigned i=0;i<RT_RX_SLOTS;i++){
        char b[36];snprintf(b,sizeof(b),"FM %u: %u.%u",(unsigned)i+1,(unsigned)(r->saved.fm[i]/100),(unsigned)((r->saved.fm[i]%100)/10));
        submenu_add_item(r->presets,b,6+i,preset_pick,r);
        snprintf(b,sizeof(b),"Save FM %u",(unsigned)i+1);submenu_add_item(r->presets,b,9+i,preset_pick,r);
    }
    view_dispatcher_switch_to_view(r->vd,r->presets_id);
}
/* Reuse the presets submenu while no receiver is active. No new view or
   persistent writes for these session-only settings. */
static void show_sound_settings(RtReceiver* r,const char* header){
    submenu_reset(r->presets);submenu_set_header(r->presets,header);
    char b[36];
    static const char* const volumes[]={"Low","Medium","High"};
    snprintf(b,sizeof(b),"Tone volume: %s",volumes[r->tone_volume]);
    submenu_add_item(r->presets,b,20,preset_pick,r);
    snprintf(b,sizeof(b),"Sub-GHz scan gate: %d",(int)r->sub_floor);
    submenu_add_item(r->presets,b,21,preset_pick,r);
    snprintf(b,sizeof(b),"FM gate: %u dBuV",(unsigned)r->fm_floor);
    submenu_add_item(r->presets,b,22,preset_pick,r);
    snprintf(b,sizeof(b),"FM pause: %u ms",(unsigned)fm_rates[r->fm_rate]);
    submenu_add_item(r->presets,b,23,preset_pick,r);
    submenu_add_item(r->presets,"Test speaker tone",24,preset_pick,r);
    submenu_add_item(r->presets,"Reset audio defaults",25,preset_pick,r);
    view_dispatcher_switch_to_view(r->vd,r->presets_id);
}
static void audio_defaults(RtReceiver* r){
    r->tone_volume=1;r->sub_floor=-110;r->fm_floor=0;r->fm_rate=0;r->activity_tones=true;
}
static void menu_header(RtReceiver* r);
static void toggle_tones(RtReceiver* r){
    r->activity_tones=!r->activity_tones;
    if(!r->activity_tones)rt_receiver_stop_alert(r);
    r->model.sound=r->activity_tones?1:0;
    menu_header(r);
}
static void tune_meter(RtReceiver* r,int direction,uint32_t now,bool repeat){
    RxModel* m=&r->model;
    if(m->mode==SubMeter||m->mode==SubAudio){
        r->sub_hz=m->mode==SubAudio&&!repeat?rt_rx_sub_fine_step(r->sub_hz,direction):rt_rx_sub_step(r->sub_hz,direction);m->valid=false;m->status=RxWait;
        if(!sub_tune(r,r->sub_hz,now))error(r,"Cannot tune Sub-GHz");
    }else if(m->mode==FmMeter){
        /* Store the latest requested channel even during an I2C measurement.
           The outstanding readback completes before any new command. */
        r->fm_freq=rt_rx_fm_step(r->fm_freq,direction);m->frequency=r->fm_freq;m->valid=false;m->status=RxWait;
        rt_receiver_stop_alert(r);
    }else if(nrf_mode(m->mode)){
        if(r->ext.nrf.state!=NrfActive)return;
        r->nrf_channel=(uint8_t)((r->nrf_channel+RT_NRF_CHANNELS+direction)%RT_NRF_CHANNELS);
        if(!rt_nrf24_tune(&r->ext.nrf,r->nrf_channel)){error(r,"NRF24 tune failed");return;}
        m->frequency=nrf_frequency(r->nrf_channel);r->sample_at=now;
        r->nrf_samples=r->nrf_hits=r->nrf_history=0;m->valid=false;m->packets=0;m->text[0]=0;
    }else if(m->mode==FmAudio){
        if(r->ext.audio.state!=TunerReady)return;
        r->fm_freq=rt_rx_fm_step(r->fm_freq,direction);m->frequency=r->fm_freq;m->valid=false;m->status=RxWait;
        if(!si4703_rx_tune(&r->ext.audio,r->fm_freq,now))error(r,"Cannot tune SI4703");
    }
}
static void action(RtReceiver* r,uint8_t key,uint32_t now){
    RxModel* m=&r->model;
    if(m->status==RxError){if(key==InputKeyOk)open_mode(r,m->mode,now);return;}
    if(m->mode==SubAudio){
        if(key==InputKeyOk){
            r->raw_sound=m->sound!=2;
            m->valid=false;m->status=RxWait;
            if(!sub_tune(r,r->sub_hz,now))error(r,"Cannot tune Sub-GHz");
        }else if(key==InputKeyDown){
            r->raw_fm=!r->raw_fm;open_mode(r,SubAudio,now);
        }else if(key==InputKeyUp){
            r->sub_hz=rt_rx_bands[(m->band+1u)%RT_SUB_BANDS].lo;open_mode(r,SubAudio,now);
        }else if(key==InputKeyLeft||key==InputKeyRight)tune_meter(r,key==InputKeyRight?1:-1,now,r->action_repeat);
        return;
    }
    if(m->mode==SubMeter&&key==InputKeyDown){
        if(m->sound){m->sound=0;sound_release(r);}
        else{m->sound=1;melody_start(r,now);}
        return;
    }
    if(m->mode==FmMeter&&key==InputKeyDown){toggle_tones(r);return;}
    if(m->mode==FmMeter&&key==InputKeyUp){
        r->fm_floor=(uint8_t)((r->fm_floor+10u)%60u);m->tone_floor=(int8_t)r->fm_floor;
        rt_receiver_stop_alert(r);return;
    }
    if(scan_mode(m->mode)){
        if(key==InputKeyUp&&m->mode==SubScan){r->sub_hz=rt_rx_bands[(m->band+1u)%RT_SUB_BANDS].lo;open_mode(r,SubScan,now);}
        else if(key==InputKeyOk&&m->status==RxDone)open_mode(r,m->mode,now);
        else if(m->status==RxDone&&(key==InputKeyRight||key==InputKeyLeft)){
            m->cursor=(uint8_t)((m->cursor+bins(m)+(key==InputKeyRight?1:-1))%bins(m));
        }else if(m->status==RxDone&&key==InputKeyDown){
            uint32_t f=bin_frequency(m,m->cursor);
            if(m->mode==SubScan){r->sub_hz=f;open_mode(r,SubMeter,now);}
            else if(m->mode==NrfScan){r->nrf_channel=m->cursor;open_mode(r,NrfMeter,now);}
            else{r->fm_freq=(uint16_t)f;open_mode(r,FmMeter,now);}
        }
    }else if(key==InputKeyOk&&!nrf_mode(m->mode)){r->fm_preset_target=m->mode==FmAudio?FmAudio:FmMeter;show_presets(r,"Frequency presets");}
    else if(key==InputKeyLeft||key==InputKeyRight)tune_meter(r,key==InputKeyRight?1:-1,now,r->action_repeat);
    else if(key==InputKeyUp&&m->mode==SubMeter){
        m->band=(uint8_t)((m->band+1u)%RT_SUB_BANDS);
        r->sub_hz=rt_rx_bands[m->band].lo;m->valid=false;m->status=RxWait;
        if(!sub_tune(r,r->sub_hz,now))error(r,"Cannot tune Sub-GHz");
    }else if(m->mode==FmAudio&&(key==InputKeyUp||key==InputKeyDown)){
        int v=(int)r->ext.audio.volume+(key==InputKeyUp?1:-1);
        if(v>=0&&v<=15&&r->ext.audio.state==TunerReady)si4703_rx_volume(&r->ext.audio,(uint8_t)v);
    }
}
static void scan_sample(RtReceiver* r,uint32_t now){
    RxModel* m=&r->model;
    uint8_t v=level_scale(m);unsigned i=m->count;
    if(i>=bins(m))return;
    sound_level(r,now);
    m->plot[i]=v;if(i==0||v>m->plot[m->peak])m->peak=(uint8_t)i;
    ++m->count;m->valid=true;
    if(m->count==bins(m)){
        m->status=RxDone;m->cursor=m->peak;hw_stop(r);return;
    }
    uint32_t f=bin_frequency(m,m->count);m->frequency=f;m->status=RxLive;
    if(m->mode==SubScan){if(!sub_tune(r,f,now))error(r,"Scan tune failed");}
    else if(m->mode==NrfScan){if(!rt_nrf24_tune(&r->ext.nrf,m->count))error(r,"NRF24 scan failed");}
    else if(!si4713_rx_measure(&r->ext.fm,(uint16_t)f,now))error(r,"FM scan tune failed");
}
static void nrf_tick(RtReceiver* r,uint32_t now){
    RxModel* m=&r->model;RtNrfRx* n=&r->ext.nrf;
    bool waiting=n->state==NrfWaiting;
    rt_nrf24_tick(n,now,furi_ms_to_ticks(5));
    if(n->state!=NrfActive)return;
    if(waiting){r->sample_at=now;m->status=RxLive;return;}
    if(!elapsed(now,r->sample_at,50))return;
    r->sample_at=now;
    if(m->mode==NrfInbox){
        uint8_t got=0;
        if(!rt_nrf24_poll(n,m->text,&got)){error(r,rt_nrf24_error(n->error));return;}
        if(got){
            m->packets=(uint16_t)((uint32_t)m->packets+got>65535u?65535u:(uint32_t)m->packets+got);
            uint32_t crc=rt_crc32((const uint8_t*)m->text,strlen(m->text));
            if(rt_rx_notify_new(r->nrf_notified,r->nrf_last_crc,crc,now,r->nrf_last_at,furi_ms_to_ticks(10000))){
                r->nrf_notified=true;r->nrf_last_crc=crc;r->nrf_last_at=now;
                rt_receiver_packet_alert(r,now);
                NotificationApp* notifications=furi_record_open(RECORD_NOTIFICATION);
                notification_message(notifications,&sequence_single_vibro);
                furi_record_close(RECORD_NOTIFICATION);
            }
        }
        return;
    }
    bool hit;
    if(!rt_nrf24_sample(n,&hit)){error(r,rt_nrf24_error(n->error));return;}
    if(m->mode==NrfScan){
        r->nrf_samples++;r->nrf_hits+=hit;
        if(r->nrf_samples==4){
            m->level=(int16_t)(r->nrf_hits*25u);r->nrf_samples=r->nrf_hits=0;
            scan_sample(r,now);return;
        }
    }else{
        r->nrf_history=(uint8_t)((r->nrf_history<<1)|hit);
        if(r->nrf_samples<8)r->nrf_samples++;
        unsigned hits=0;for(unsigned i=0;i<r->nrf_samples;i++)hits+=(r->nrf_history>>i)&1u;
        m->level=(int16_t)(100u*hits/r->nrf_samples);m->valid=true;m->status=RxLive;
        if(hit)sound_level(r,now);
    }
    /* New receive observation; CE goes low and high with checked channel. */
    if(!rt_nrf24_tune(n,n->channel))error(r,"NRF24 sample failed");
}
static void menu_header(RtReceiver* r){
    const char* source=r->sub_dual?"DUAL":r->sub_external?"EXT":"INT";
    char title[32];snprintf(title,sizeof(title),"%s / Tones %s",source,r->activity_tones?"ON":"OFF");
    submenu_set_header(r->menu,title);
}
void rt_receiver_tick(RtReceiver* r,uint32_t now){
    if(!r)return;
    sound_service(r,now);
    uint8_t menu=r->menu_action;r->menu_action=0;
    if(menu>=1&&menu<=5){open_mode(r,(RxMode)(menu-1),now);}
    else if(menu==6){if(r->listen)r->listen(r->context,r->sub_external,r->sub_dual);}
    else if(menu==7){r->fm_preset_target=FmMeter;show_presets(r,"Frequency presets");}
    else if(menu==8||menu==9||menu==13){
        r->sub_external=menu!=8;r->sub_dual=menu==13;
        menu_header(r);
    }
    else if(menu>=10&&menu<=12){open_mode(r,(RxMode)(NrfMeter+menu-10),now);}
    else if(menu==14){r->raw_sound=true;open_mode(r,SubAudio,now);}
    else if(menu==15){toggle_tones(r);}
    else if(menu==16){show_sound_settings(r,"Receiver audio");}
    else if(menu>=40&&menu<=45){
        const char* header="Receiver audio";
        if(menu==40)r->tone_volume=(uint8_t)((r->tone_volume+1u)%3u);
        else if(menu==41)r->sub_floor=r->sub_floor>=-70?-110:(int8_t)(r->sub_floor+10);
        else if(menu==42)r->fm_floor=(uint8_t)((r->fm_floor+10u)%60u);
        else if(menu==43)r->fm_rate=(uint8_t)((r->fm_rate+1u)%3u);
        else if(menu==44){
            rt_receiver_stop_alert(r);r->tone_recent=false;
            header=sound_pulse_ex(r,now,1000,true)?"Speaker test":"Speaker busy";
        }else{rt_receiver_stop_alert(r);audio_defaults(r);menu_header(r);}
        show_sound_settings(r,header);
    }
    else if(menu>=20&&menu<32){
        unsigned p=menu-20;
        if(p<3){r->sub_hz=r->saved.sub[p];open_mode(r,SubMeter,now);}
        else if(p<6){r->saved.sub[p-3]=r->sub_hz;show_presets(r,save_presets(r)?"Preset saved":"SD save failed");}
        else if(p<9){r->fm_freq=r->saved.fm[p-6];open_mode(r,r->fm_preset_target,now);}
        else{r->saved.fm[p-9]=r->fm_freq;show_presets(r,save_presets(r)?"Preset saved":"SD save failed");}
    }
    if(!r->open)return;
    uint8_t a=r->action;r->action=0;if(a)action(r,a-1,now);
    if(!r->open)return;
    RxModel* m=&r->model;
    if(m->status==RxError||m->status==RxDone){refresh(r);return;}
    if(sub_mode(m->mode)){
        if(r->sub_owned&&elapsed(now,r->sample_at,r->sub_wait?100u:150u)){
            float sample=subghz_devices_get_rssi(r->dev);
            if(!(sample>=-150.0f&&sample<=10.0f)){error(r,"Invalid RSSI");refresh(r);return;}
            m->level=(int16_t)sample;m->valid=true;m->status=RxLive;r->sub_wait=false;r->sample_at=now;
            if(m->mode==SubScan)scan_sample(r,now);
            else sound_level(r,now);
        }
    }else if(nrf_mode(m->mode)){
        nrf_tick(r,now);
    }else if(m->mode==FmAudio){
        si4703_rx_tick(&r->ext.audio,now);
        if(r->ext.audio.state==TunerFault)error(r,si4703_rx_error(r->ext.audio.error));
        else if(r->ext.audio.state==TunerReady){
            m->level=r->ext.audio.rssi;m->volume=r->ext.audio.volume;m->stereo=r->ext.audio.stereo;m->valid=true;m->status=RxLive;
            /* Audio from SI4703 remains on the module output, not the buzzer.
               A restrained periodic RSSI indicator is the only local sound. */
            if(elapsed(now,r->sample_at,500)){r->sample_at=now;sound_level(r,now);}
        }
    }else{
        bool was_ready=r->ext.fm.state==SiRxReady;
        si4713_rx_tick(&r->ext.fm,now);
        if(r->ext.fm.state==SiRxFault)error(r,si4713_rx_error(r->ext.fm.error));
        else if(r->ext.fm.state==SiRxReady){
            if(m->mode==FmScan){
                m->level=r->ext.fm.rnl;m->valid=true;m->status=RxLive;scan_sample(r,now);
            }else if(r->ext.fm.measured!=r->fm_freq){
                /* Discard a stale channel result; service latest tuning input. */
                if(!si4713_rx_measure(&r->ext.fm,r->fm_freq,now))error(r,"Cannot tune SI4713");
            }else if(!was_ready||!m->valid){
                m->level=r->ext.fm.rnl;m->valid=true;m->status=RxLive;r->sample_at=now;
                sound_level(r,now); /* exactly one tone decision per verified sample */
            }else if(elapsed(now,r->sample_at,fm_rates[r->fm_rate])){
                if(!si4713_rx_measure(&r->ext.fm,r->fm_freq,now))error(r,"FM measure failed");
            }
        }
    }
    refresh(r);
}
RtReceiver* rt_receiver_alloc(ViewDispatcher* vd,Storage* st,uint32_t menu_id,uint32_t view_id,uint32_t presets_id,uint32_t main_id,RtRxListen listen,void* context){
    RtReceiver* r=calloc(1,sizeof(*r));if(!r)return NULL;
    receiver_instance=r;r->fm_preset_target=FmMeter;
    r->vd=vd;r->storage=st;r->menu_id=menu_id;r->view_id=view_id;r->presets_id=presets_id;r->main_id=main_id;r->listen=listen;r->context=context;
    r->sub_hz=433920000u;r->fm_freq=8810;r->nrf_channel=40;audio_defaults(r);r->raw_fm=true;load_presets(r);
    r->menu=submenu_alloc();r->presets=submenu_alloc();r->view=view_alloc();
    menu_header(r);
    static const struct{uint8_t id;const char* label;} items[]={
        {13,"  Sub-GHz raw listen"},{2,"  FM level (SI4713)"},{3,"  FM channel scan"},
        {0,"  Sub-GHz signal meter"},{1,"  Sub-GHz band scan"},{15,"  Receiver audio settings"},
        {14,"  Toggle activity tones"},{5,"  Listen for messages"},{6,"  Frequency presets"},
        {7,"  Use internal CC1101"},{8,"  Use external CC1101"},{4,"  FM audio (SI4703)"},
        {12,"  Use PINGEQUA CC1101"},{9,"  Dual 2.4 GHz meter"},{10,"  Dual 2.4 GHz scan"},{11,"  Dual 2.4 GHz text"}};
    for(unsigned i=0;i<sizeof(items)/sizeof(items[0]);i++)submenu_add_item(r->menu,items[i].label,items[i].id,menu_pick,r);
    View* menu_root=rt_marked_menu_init(&r->menu_mark,submenu_get_view(r->menu),RtMarkLock);
    view_set_previous_callback(menu_root,prev_main);view_set_previous_callback(submenu_get_view(r->presets),prev_menu);
    view_allocate_model(r->view,ViewModelTypeLocking,sizeof(RxModel));
    with_view_model(r->view,RxModel* m,{memset(m,0,sizeof(*m));},false);
    view_set_context(r->view,r);view_set_draw_callback(r->view,draw);view_set_input_callback(r->view,input);view_set_exit_callback(r->view,close_view);view_set_previous_callback(r->view,prev_menu);
    view_dispatcher_add_view(vd,menu_id,menu_root);view_dispatcher_add_view(vd,presets_id,submenu_get_view(r->presets));view_dispatcher_add_view(vd,view_id,r->view);
    return r;
}
void rt_receiver_open(RtReceiver* r){r->menu_action=0;view_dispatcher_switch_to_view(r->vd,r->menu_id);}
bool rt_receiver_busy(const RtReceiver* r){return r&&r->open;}
bool rt_receiver_hold_dual_listener(RtReceiver* r){return r&&!r->open&&rt_dual_cc_hold(&r->dual);}
void rt_receiver_release_dual_listener(RtReceiver* r){if(r&&!r->open)rt_dual_close(&r->dual);}
void rt_receiver_free(RtReceiver* r){
    if(!r)return;
    hw_stop(r);
    if(r->melody_timer){furi_event_loop_timer_free(r->melody_timer);r->melody_timer=NULL;}
    view_dispatcher_remove_view(r->vd,r->menu_id);view_dispatcher_remove_view(r->vd,r->presets_id);view_dispatcher_remove_view(r->vd,r->view_id);
    rt_marked_menu_free(&r->menu_mark);
    submenu_free(r->menu);submenu_free(r->presets);view_free(r->view);receiver_instance=NULL;free(r);
}
