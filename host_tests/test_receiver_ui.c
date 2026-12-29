/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#include <assert.h>
#include <stdio.h>
/* Compile the real UI orchestration against deliberately small SDK mocks.
 * Real receiver chip command sequences are tested separately. */
#include "../radio_two/rt_receiver.c"
static const SubGhzDevice internal={false},external={true};
static bool initialized,active,rx,ext_connected,ext_begin_ok,external_active;
static unsigned fm_stops,tuner_stops,listen_calls,raw_starts,raw_stops,tone_starts,speaker_releases;
static bool speaker_busy,speaker_owned,raw_receiving,mirror;
static FuriHalSubGhzPreset loaded_preset;
static unsigned fm_delay_ticks,fm_ticks_left,fm_requests;
static float last_volume;
static uint32_t tuned,now;
static FuriEventLoopTimer* mock_timer;
static bool capture_melody,speaker_on;
static unsigned event_count;
static struct {uint32_t at;float hz;} events[300];
static void record_event(float hz){
    if(capture_melody){assert(event_count<300);events[event_count].at=now;events[event_count++].hz=hz;}
}
uint32_t furi_get_tick(void){return now;}
FuriEventLoopTimer* furi_event_loop_timer_alloc(FuriEventLoop* loop,FuriEventLoopTimerCallback cb,FuriEventLoopTimerType type,void* context){
    assert(loop&&cb&&type==FuriEventLoopTimerTypeOnce&&!mock_timer);
    mock_timer=calloc(1,sizeof(*mock_timer));assert(mock_timer);
    mock_timer->cb=cb;mock_timer->context=context;return mock_timer;
}
void furi_event_loop_timer_start(FuriEventLoopTimer* t,uint32_t delay){assert(t==mock_timer&&delay>0);t->due=now+delay;t->running=true;}
void furi_event_loop_timer_stop(FuriEventLoopTimer* t){assert(t==mock_timer);t->running=false;}
void furi_event_loop_timer_free(FuriEventLoopTimer* t){assert(t==mock_timer&&!t->running);free(t);mock_timer=NULL;}
static void advance_time(uint32_t ms){
    uint32_t end=now+ms;
    while(mock_timer&&mock_timer->running&&(int32_t)(mock_timer->due-end)<=0){
        now=mock_timer->due;mock_timer->running=false;mock_timer->cb(mock_timer->context);
    }
    now=end;
}
const GpioPin gpio_speaker={99};
bool furi_hal_speaker_acquire(uint32_t timeout){assert(!speaker_owned&&timeout==0);if(speaker_busy)return false;speaker_owned=true;return true;}
void furi_hal_speaker_release(void){assert(speaker_owned&&!mirror&&!raw_receiving);speaker_owned=false;speaker_on=false;speaker_releases++;}
void furi_hal_speaker_start(float hz,float volume){assert(speaker_owned&&!raw_receiving&&!mirror&&hz>=300&&hz<=1550&&volume>0&&volume<=0.65f);tone_starts++;last_volume=volume;speaker_on=true;record_event(hz);}
void furi_hal_speaker_stop(void){assert(speaker_owned);speaker_on=false;record_event(0);}

static bool last_listen_ext,last_listen_dual;
uint32_t furi_ms_to_ticks(uint32_t n){return n;}
void furi_delay_ms(uint32_t n){(void)n;}
void subghz_devices_init(void){assert(!initialized);initialized=true;}
void subghz_devices_deinit(void){assert(initialized&&!active&&!rx&&!raw_receiving&&!mirror);initialized=false;}
const SubGhzDevice* subghz_devices_get_by_name(const char* p){assert(initialized);return !strcmp(p,"cc1101_ext")?&external:&internal;}
bool subghz_devices_begin(const SubGhzDevice* d){assert(initialized&&!active);active=true;external_active=d->ext;return d->ext?ext_begin_ok:false;}
void subghz_devices_end(const SubGhzDevice* d){assert(initialized&&active&&d->ext==external_active&&!rx);active=false;}
bool subghz_devices_is_connect(const SubGhzDevice* d){assert(initialized&&d->ext);return ext_connected;}
bool subghz_devices_is_frequency_valid(const SubGhzDevice* d,uint32_t f){assert(active&&d->ext==external_active);return rt_rx_band(f)>=0;}
void subghz_devices_reset(const SubGhzDevice* d){assert(active&&d->ext==external_active);}
void subghz_devices_idle(const SubGhzDevice* d){assert(active&&d->ext==external_active&&!raw_receiving);rx=false;}
void subghz_devices_sleep(const SubGhzDevice* d){assert(active&&!rx&&d->ext==external_active);}
void subghz_devices_load_preset(const SubGhzDevice* d,FuriHalSubGhzPreset p,uint8_t* data){assert(active&&d->ext==external_active&&(p==FuriHalSubGhzPresetOok650Async||p==FuriHalSubGhzPreset2FSKDev238Async)&&!data);loaded_preset=p;}
uint32_t subghz_devices_set_frequency(const SubGhzDevice* d,uint32_t f){assert(active&&!rx&&d->ext==external_active&&rt_rx_band(f)>=0);tuned=f;return f;}
void subghz_devices_flush_rx(const SubGhzDevice* d){assert(active&&!rx&&!raw_receiving&&d->ext==external_active);}
void subghz_devices_set_async_mirror_pin(const SubGhzDevice* d,const GpioPin* pin){assert(active&&!raw_receiving&&speaker_owned&&d->ext==external_active);if(pin)assert(pin==&gpio_speaker);mirror=pin!=NULL;}
void subghz_devices_start_async_rx(const SubGhzDevice* d,void* cb,void* ctx){assert(active&&!rx&&!raw_receiving&&mirror&&speaker_owned&&d->ext==external_active&&cb);((void(*)(bool,uint32_t,void*))cb)(true,100,ctx);raw_receiving=rx=true;raw_starts++;}
void subghz_devices_stop_async_rx(const SubGhzDevice* d){assert(active&&raw_receiving&&rx&&mirror&&speaker_owned&&d->ext==external_active);raw_receiving=rx=false;raw_stops++;}
void subghz_devices_set_rx(const SubGhzDevice* d){assert(active&&d->ext==external_active);rx=true;}
float subghz_devices_get_rssi(const SubGhzDevice* d){assert(active&&rx&&d->ext==external_active);return -80.0f+(tuned%7);}
bool si4713_rx_begin(Si4713Rx* r,uint16_t f,uint32_t t){(void)t;assert(!active&&!r->reset_owned);r->reset_owned=true;r->state=SiRxBusy;r->requested=f;fm_ticks_left=fm_delay_ticks;return true;}
bool si4713_rx_measure(Si4713Rx* r,uint16_t f,uint32_t t){(void)t;assert(r->state==SiRxReady);r->state=SiRxBusy;r->requested=f;fm_ticks_left=fm_delay_ticks;fm_requests++;return true;}
void si4713_rx_tick(Si4713Rx* r,uint32_t t){(void)t;if(r->state==SiRxBusy){if(fm_ticks_left){--fm_ticks_left;return;}r->state=SiRxReady;r->measured=r->requested;r->rnl=42;}}
void si4713_rx_stop(Si4713Rx* r){if(r->reset_owned)fm_stops++;memset(r,0,sizeof(*r));}
const char* si4713_rx_error(uint8_t e){(void)e;return "mock FM fault";}
bool si4703_rx_begin(Si4703Rx* r,uint16_t f,uint32_t t){(void)t;assert(!active&&!r->reset_owned);r->reset_owned=true;r->state=TunerBusy;r->requested=f;r->volume=1;return true;}
bool si4703_rx_tune(Si4703Rx* r,uint16_t f,uint32_t t){(void)t;r->requested=f;r->state=TunerBusy;return true;}
bool si4703_rx_volume(Si4703Rx* r,uint8_t v){r->volume=v;return true;}
void si4703_rx_tick(Si4703Rx* r,uint32_t t){(void)t;if(r->state==TunerBusy){r->state=TunerReady;r->measured=r->requested;r->rssi=42;}}
void si4703_rx_stop(Si4703Rx* r){if(r->reset_owned)tuner_stops++;memset(r,0,sizeof(*r));}
const char* si4703_rx_error(uint8_t e){(void)e;return "mock tuner fault";}
static void listen(void* c,bool ext,bool dual){(void)c;assert(!initialized);listen_calls++;last_listen_ext=ext;last_listen_dual=dual;}
bool rt_dual_nrf_open(RtDualBus* b,RtNrfIo* io){assert(!initialized&&!b->nrf_init);b->nrf_init=true;memset(io,0,sizeof(*io));return true;}
bool rt_dual_cc_hold(RtDualBus* b){assert(!initialized&&!b->nrf_init);b->nrf_init=true;return true;}
void rt_dual_close(RtDualBus* b){memset(b,0,sizeof(*b));}
bool rt_nrf24_begin(RtNrfRx* r,const RtNrfIo* io,RtNrfMode mode,uint8_t ch,uint32_t t){(void)io;(void)t;r->state=NrfWaiting;r->mode=mode;r->channel=ch;return true;}
void rt_nrf24_stop(RtNrfRx* r){memset(r,0,sizeof(*r));}
void rt_nrf24_tick(RtNrfRx* r,uint32_t n,uint32_t w){(void)n;(void)w;if(r->state==NrfWaiting)r->state=NrfActive;}
bool rt_nrf24_tune(RtNrfRx* r,uint8_t ch){assert(r->state==NrfActive&&ch<RT_NRF_CHANNELS);r->channel=ch;return true;}
bool rt_nrf24_sample(RtNrfRx* r,bool* hit){assert(r->state==NrfActive&&r->mode==NrfEnergy);*hit=r->channel&1;return true;}
bool rt_nrf24_poll(RtNrfRx* r,char text[RT_NRF_TEXT_MAX+1],uint8_t* got){assert(r->state==NrfActive&&r->mode==NrfPacket);*got=1;strcpy(text,"Test text");return true;}
const char* rt_nrf24_error(uint8_t e){(void)e;return "mock NRF fault";}
static void tick_ui(RtReceiver* r){rt_receiver_tick(r,now);advance_time(50);}
static void select_item(RtReceiver* r,Submenu* menu,unsigned i){assert(menu->v->context==menu&&i<menu->n);menu->cb[i](menu->context[i],menu->id[i]);tick_ui(r);}
static void select_root(RtReceiver* r,unsigned id){for(unsigned i=0;i<r->menu->n;i++)if(r->menu->id[i]==id){select_item(r,r->menu,i);return;}assert(false);}
static void key(RtReceiver* r,InputKey k){InputEvent e={k,InputTypeShort};assert(r->view->input(&e,r->view->context));tick_ui(r);}
static void back(RtReceiver* r){
    View* v=r->vd->views[r->vd->current];
    view_dispatcher_switch_to_view(r->vd,v->previous(v->context));
    tick_ui(r);
}
int main(void){
    Storage storage={0};ViewDispatcher vd={0};
    RtReceiver* r=rt_receiver_alloc(&vd,&storage,8,9,10,0,listen,NULL);assert(r);
    rt_receiver_open(r);assert(vd.current==8);
    select_root(r,0);assert(vd.current==9&&rt_receiver_busy(r)&&active&&!external_active);
    for(unsigned i=0;i<6;i++)tick_ui(r);
    assert(r->model.valid&&r->model.status==RxLive&&r->model.frequency==433920000u&&tone_starts==0&&!r->model.sound&&!mock_timer);
    key(r,InputKeyRight);assert(r->sub_hz==434020000u);
    key(r,InputKeyOk);assert(vd.current==10&&!active&&!initialized&&!rt_receiver_busy(r));
    /* Find Save Sub 1 (display order is alternating load/save). */
    select_item(r,r->presets,1);assert(!strcmp(r->presets->header,"Preset saved")&&r->saved.sub[0]==434020000u);
    select_item(r,r->presets,0);assert(vd.current==9&&r->model.frequency==434020000u&&!r->model.sound);
    back(r);assert(vd.current==8&&!active&&!initialized);
    select_root(r,1);for(unsigned i=0;i<500&&r->model.status!=RxDone;i++)tick_ui(r);
    assert(r->model.status==RxDone&&r->model.count==RT_SUB_BINS&&!active&&!initialized);
    key(r,InputKeyDown);assert(r->model.mode==SubMeter&&active&&vd.current==9);back(r);
    select_root(r,3);for(unsigned i=0;i<150&&r->model.status!=RxDone;i++)tick_ui(r);
    assert(r->model.count==RT_FM_BINS&&r->model.status==RxDone&&fm_stops>0);
    key(r,InputKeyDown);assert(r->model.mode==FmMeter);back(r);
    select_root(r,4);assert(r->model.mode==FmAudio&&r->model.status==RxLive);key(r,InputKeyUp);assert(r->model.volume==2);back(r);assert(tuner_stops>0);
    select_root(r,8);assert(r->sub_external);
    select_root(r,0);assert(r->model.status==RxError&&!initialized&&!active);back(r);
    ext_connected=true;ext_begin_ok=false;
    select_root(r,0);assert(r->model.status==RxError&&!initialized&&!active);back(r);
    ext_begin_ok=true;
    select_root(r,0);assert(active&&external_active);back(r);assert(!active&&!initialized);
    select_root(r,5);assert(listen_calls==1&&last_listen_ext);
    select_root(r,7);assert(!r->sub_external);
    select_root(r,5);assert(listen_calls==2&&!last_listen_ext);
    select_root(r,12);assert(r->sub_dual&&r->sub_external);
    select_root(r,0);assert(active&&r->dual.nrf_init);back(r);assert(!active&&!r->dual.nrf_init);
    select_root(r,5);assert(last_listen_ext&&last_listen_dual);
    assert(rt_receiver_hold_dual_listener(r));rt_receiver_release_dual_listener(r);assert(!r->dual.nrf_init);
    select_root(r,9);assert(r->model.mode==NrfMeter&&r->dual.nrf_init);
    for(unsigned i=0;i<9;i++)tick_ui(r);
    assert(r->model.valid);
    key(r,InputKeyRight);assert(r->model.frequency==2441000000u);back(r);assert(!r->dual.nrf_init);
    select_root(r,10);
    for(unsigned i=0;i<400&&r->model.status!=RxDone;i++)tick_ui(r);
    assert(r->model.status==RxDone&&r->model.count==RT_NRF_CHANNELS&&!r->dual.nrf_init);
    key(r,InputKeyDown);assert(r->model.mode==NrfMeter&&r->dual.nrf_init);back(r);
    select_root(r,11);for(unsigned i=0;i<4;i++)tick_ui(r);
    assert(r->model.mode==NrfInbox&&r->model.packets&&!strcmp(r->model.text,"Test text"));back(r);
    puts("PASS dual CC1101 source, held handoff, NRF24 meter, complete scan, packet display and exit cleanup");
    /* Raw sound is opt-in per view, SDK mirror on the selected device.
       Both presets, precise steps, retune, mute, speaker contention, exit. */
    select_root(r,7);
    select_root(r,13);
    assert(r->model.mode==SubAudio&&r->raw_async&&speaker_owned&&mirror&&raw_receiving&&loaded_preset==FuriHalSubGhzPreset2FSKDev238Async&&!external_active);
    for(unsigned i=0;i<5;i++)tick_ui(r);
    assert(r->model.valid);
    uint32_t f=r->sub_hz;
    unsigned raw_before=raw_starts;
    key(r,InputKeyRight);
    assert(r->sub_hz==rt_rx_sub_fine_step(f,1)&&raw_starts==raw_before+1&&raw_receiving);
    key(r,InputKeyOk);assert(!raw_receiving&&!speaker_owned&&!mirror&&rx&&r->model.sound==0);
    speaker_busy=true;key(r,InputKeyOk);assert(!raw_receiving&&!speaker_owned&&rx&&r->model.sound==3);
    speaker_busy=false;key(r,InputKeyOk);assert(raw_receiving&&speaker_owned&&r->model.sound==2);
    key(r,InputKeyDown);assert(raw_receiving&&loaded_preset==FuriHalSubGhzPresetOok650Async);
    key(r,InputKeyUp);assert(raw_receiving&&r->model.band==2);
    back(r);assert(!raw_receiving&&!mirror&&!speaker_owned&&!active&&raw_starts==raw_stops);
    select_root(r,8);select_root(r,13);
    assert(raw_receiving&&external_active);back(r);assert(!raw_receiving&&!speaker_owned);
    select_root(r,12);select_root(r,13);
    assert(raw_receiving&&external_active&&r->dual.nrf_init);back(r);
    assert(!raw_receiving&&!speaker_owned&&!r->dual.nrf_init&&raw_starts==raw_stops);
    /* Tone toggle, quiet/unavailable speaker must not disrupt RF. */
    unsigned before=tone_starts;
    select_root(r,14);assert(!r->activity_tones);
    select_root(r,0);for(unsigned i=0;i<8;i++)tick_ui(r);
    assert(r->model.valid&&tone_starts==before&&!speaker_owned);back(r);
    select_root(r,14);assert(r->activity_tones);
    speaker_busy=true;select_root(r,2);for(unsigned i=0;i<30;i++)tick_ui(r);
    assert(r->model.valid&&tone_starts==before&&!speaker_owned);
    speaker_busy=false;for(unsigned i=0;i<30;i++)tick_ui(r);
    assert(tone_starts>before);back(r);assert(!speaker_owned);
    before=tone_starts;
    select_root(r,11);for(unsigned i=0;i<5;i++)tick_ui(r);
    assert(tone_starts>before&&r->model.packets);back(r);assert(!speaker_owned);
    rt_receiver_packet_alert(r,now);assert(speaker_owned&&r->tone_active);
    rt_receiver_stop_alert(r);assert(!speaker_owned&&!r->tone_active);
    rt_receiver_packet_alert(r,now+200);assert(speaker_owned);
    rt_receiver_tick(r,now+250);assert(!speaker_owned);
    now+=300;
    rt_receiver_packet_alert(r,UINT32_MAX-25);assert(speaker_owned);
    rt_receiver_tick(r,25);assert(!speaker_owned);
    puts("PASS raw CC1101 internal/external/dual, FM/OOK, retune, mute, busy speaker and ordered release; all reception tones and packet alerts");
    /* Preferred hardware first; audio options reuse presets allocation.
       Check every choice, volume selection, muted test tone and reset. */
    assert(r->menu->id[0]==13&&r->menu->id[1]==2&&r->menu->id[2]==3);
    select_root(r,15);assert(vd.current==10&&r->presets->n==6);
    select_item(r,r->presets,0);assert(r->tone_volume==2);
    select_item(r,r->presets,0);assert(r->tone_volume==0);
    select_item(r,r->presets,0);assert(r->tone_volume==1);
    select_item(r,r->presets,0);assert(r->tone_volume==2);
    for(unsigned i=0;i<4;i++)select_item(r,r->presets,1);
    assert(r->sub_floor==-70);
    for(unsigned i=0;i<5;i++)select_item(r,r->presets,2);
    assert(r->fm_floor==50);
    select_item(r,r->presets,3);assert(fm_rates[r->fm_rate]==250);
    select_item(r,r->presets,3);assert(fm_rates[r->fm_rate]==1000);
    select_item(r,r->presets,3);assert(fm_rates[r->fm_rate]==500);
    select_item(r,r->presets,3);assert(fm_rates[r->fm_rate]==250);
    r->activity_tones=false;before=tone_starts;
    select_item(r,r->presets,4);assert(tone_starts==before+1&&speaker_owned&&last_volume>0.6f);
    tick_ui(r);assert(!speaker_owned);
    speaker_busy=true;select_item(r,r->presets,4);assert(!speaker_owned&&!strcmp(r->presets->header,"Speaker busy"));speaker_busy=false;
    back(r);select_root(r,14);assert(r->activity_tones);
    before=tone_starts;select_root(r,7);select_root(r,0);for(unsigned i=0;i<12;i++)tick_ui(r);
    assert(r->model.valid&&tone_starts==before&&!r->model.sound);key(r,InputKeyDown);
    assert(r->activity_tones&&r->model.sound==1&&r->melody_active&&speaker_owned);
    key(r,InputKeyDown);assert(!r->model.sound&&r->activity_tones&&!speaker_owned&&!mock_timer->running);
    back(r);before=tone_starts;
    select_root(r,2);for(unsigned i=0;i<30;i++)tick_ui(r);
    assert(r->model.valid&&r->model.level==42&&tone_starts==before&&r->model.tone_floor==50);
    key(r,InputKeyUp);assert(r->fm_floor==0&&r->model.tone_floor==0);
    for(unsigned i=0;i<20;i++)tick_ui(r);
    assert(tone_starts>before&&last_volume>0.6f);
    key(r,InputKeyDown);assert(!r->activity_tones&&!speaker_owned);back(r);
    select_root(r,15);select_item(r,r->presets,5);
    assert(r->tone_volume==1&&r->sub_floor==-110&&r->fm_floor==0&&r->fm_rate==0&&r->activity_tones);back(r);
    /* Slow hardware: retain latest desired channel and do not play stale measurements. */
    fm_delay_ticks=4;fm_requests=0;before=tone_starts;
    select_root(r,2);uint16_t first=r->fm_freq;
    key(r,InputKeyRight);key(r,InputKeyRight);
    uint16_t desired=rt_rx_fm_step(rt_rx_fm_step(first,1),1);
    assert(r->fm_freq==desired&&r->model.frequency==desired&&!r->model.valid);
    for(unsigned i=0;i<3;i++)tick_ui(r);
    assert(fm_requests==1&&r->ext.fm.requested==desired&&!r->model.valid&&tone_starts==before);
    for(unsigned i=0;i<8;i++)tick_ui(r);
    assert(r->model.valid&&r->ext.fm.measured==desired&&r->model.frequency==desired&&tone_starts==before+1);
    /* A new move while ready issues only one request. */
    key(r,InputKeyLeft);assert(!r->model.valid&&r->ext.fm.requested!=desired);
    back(r);assert(!speaker_owned);fm_delay_ticks=0;
    puts("PASS primary receiver ordering, audio volume, gates, mute, test speaker, refresh pause, queued SI4713 tuning and stale-result suppression");
    /* Exact 64-note user sequence, two continuous eight-second cycles,
       independent meter mute, retune with unchanged phase, cleanup. */
    select_root(r,7);select_root(r,0);
    before=tone_starts;for(unsigned i=0;i<8;i++)tick_ui(r);
    assert(tone_starts==before&&!r->model.sound&&!speaker_owned);
    assert(rt_meter_note_count==64&&rt_meter_step_ms==125&&rt_meter_gate_ms==60);
    event_count=0;capture_melody=true;uint32_t origin=now;
    key(r,InputKeyDown);
    assert(r->melody_active&&r->model.sound==1&&speaker_owned);
    for(unsigned i=0;i<319;i++)tick_ui(r);
    assert(event_count==257); /* two complete cycles plus next first note */
    for(unsigned i=0;i<128;i++){
        assert(events[i*2].at==origin+i*125u);
        assert(events[i*2].hz==rt_meter_note_hz((uint8_t)(i%64)));
        assert(events[i*2+1].at==origin+i*125u+60u&&events[i*2+1].hz==0);
    }
    assert(events[256].at==origin+16000&&events[256].hz==rt_meter_note_hz(0));
    capture_melody=false;
    unsigned releases=speaker_releases;
    key(r,InputKeyRight);key(r,InputKeyUp);
    assert(r->melody_active&&speaker_owned&&speaker_releases==releases&&r->model.sound==1);
    key(r,InputKeyDown);assert(!r->model.sound&&!r->melody_active&&!speaker_owned&&!mock_timer->running);
    before=tone_starts;for(unsigned i=0;i<5;i++)tick_ui(r);assert(tone_starts==before);
    speaker_busy=true;key(r,InputKeyDown);assert(r->model.sound==3&&!speaker_owned&&!r->melody_active);
    speaker_busy=false;for(unsigned i=0;i<5;i++)tick_ui(r);
    assert(r->model.sound==1&&r->melody_active&&speaker_owned);
    back(r);assert(!r->melody_active&&!speaker_owned&&!mock_timer->running);
    select_root(r,0);assert(!r->model.sound);back(r);
    /* Timer rollover, delayed callback skips obsolete notes and resumes absolute phase. */
    now=UINT32_MAX-100;select_root(r,0);origin=now;
    key(r,InputKeyDown);assert(r->melody_active);
    advance_time(100);assert(r->melody_slot==1&&speaker_on);
    now=origin+370u;assert(mock_timer->running);
    mock_timer->running=false;mock_timer->cb(mock_timer->context);
    assert(r->melody_slot==2&&!speaker_on&&mock_timer->due==origin+375u);
    advance_time(5);assert(r->melody_slot==3&&speaker_on);
    back(r);assert(!speaker_owned&&!mock_timer->running);
    puts("PASS user MIDI 64 pitches, two exact 8-second loops, 60 ms gates, default mute, retune, speaker contention, late callback, tick rollover and stop");
    /* Queued selection followed by Back must not open a hidden receiver. */
    r->menu->cb[0](r->menu->context[0],r->menu->id[0]);back(r);assert(vd.current==0&&!active&&!initialized);
    rt_receiver_free(r);assert(!vd.views[8]&&!vd.views[9]&&!vd.views[10]&&!mock_timer);
    r=rt_receiver_alloc(&vd,&storage,8,9,10,0,listen,NULL);assert(r->saved.sub[0]==434020000u);rt_receiver_free(r);
    puts("PASS receiver UI lifecycle, internal begin-without-callback, scans, presets, optional tuner, external missing/failure/success, listener selection, cancellation and reload");
}
