/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#include <furi.h>
#include <furi_hal.h>
#include <lib/subghz/subghz_tx_rx_worker.h>
#include <lib/subghz/devices/devices.h>
#include <gui/gui.h>
#include <gui/view_dispatcher.h>
#include <gui/modules/submenu.h>
#include <gui/modules/text_input.h>
#include <gui/modules/widget.h>
#include <dialogs/dialogs.h>
#include <storage/storage.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "si4713_probe.h"
#include "si4713_tx.h"
#include "fm_actions.h"
#include "rt_protocol.h"
#include "rt_media.h"
#include "rt_receiver.h"
#include "rt_rx_math.h"
#include "rt_intro.h"
#include "rt_corner_marks.h"
#include "rt_startup_settings.h"
#include <notification/notification_messages.h>

#define DIR EXT_PATH("apps_data/radio_two")
#define LIMIT RT_TEXT_MAX
#define APP_VERSION "1.24"

enum { Main, Edit, Radio, Info, Home, Library, Profiles, FmView, LegacyViewCount, ReceiverMenu=LegacyViewCount, ReceiverMeasure, ReceiverPresets, IntroView };
typedef struct {
    uint16_t frequency, fault_frequency;
    uint8_t state, error, stage, power, cap, audio_flags, mode;
    uint8_t fault_mode, fault_expected_power, fault_reported_power;
    int8_t audio_level;
    bool armed, audio_valid, arm_expired, fault_readback;
} FmModel;
typedef struct {
    ViewDispatcher* vd;
    Submenu* menu;
    Submenu* radio;
    RtMarkedMenu radio_mark;
    TextInput* edit;
    Widget* info;
    View* home;
    Submenu* library;
    Submenu* profiles;
    RtReceiver* receiver;
    RtIntro* intro;
    RtStartupSettings startup;
    bool inbox_listening, inbox_notified;
    uint32_t inbox_crc, inbox_at;
    uint32_t session_start, heap_low, heap_sample_tick;
    View* fm_view;
    Si4713Tx fm_tx;
    uint32_t fm_arm_at;
    uint16_t fm_frequency;
    bool fm_open, fm_armed, fm_arm_expired;
    uint8_t fm_pending_action;
    uint8_t slot, profile;
    bool dashboard;
    uint32_t ack_start;
    Storage* storage;
    DialogsApp* dialogs;
    char message[LIMIT+1];
    char quick_text[LIMIT+1];
    uint8_t radio_mode;
    char audio_path[256];
    File* audio_file;
    uint32_t audio_rate, audio_left, audio_size;
    uint16_t audio_channels, audio_bits;
    bool audio_playing;
    SubGhzTxRxWorker* worker;
    uint32_t last_send, last_rx;
    size_t sent, received, expected;
    uint8_t frame[RT_FRAME_SIZE];
    bool waiting_ack, ack_pending;
    uint32_t checksum;
    uint8_t ack[8];
    size_t ack_received;
    bool sending;
    bool active;
    uint32_t pending_action;
    bool stop_requested;
    bool file_mode, file_done, file_wait;
    File* transfer;
    uint32_t file_id, file_pos, file_size, file_tick, file_begin_tick;
    uint8_t packet[32], incoming[32], fill;
    RtMediaKind file_kind;
    char receive_path[96];
} App;

/* Widget owns its view context; keep navigation context separate. */
static App* current_app;

static uint16_t le16(const unsigned char* p) { return (uint16_t)p[0] | ((uint16_t)p[1]<<8); }
static uint32_t le32(const unsigned char* p) { return (uint32_t)p[0] | ((uint32_t)p[1]<<8) | ((uint32_t)p[2]<<16) | ((uint32_t)p[3]<<24); }
static void splash_draw(Canvas* c);
static void home_draw(Canvas* c, void* model) {
    UNUSED(model);
    canvas_clear(c);
    if(current_app && current_app->dashboard) {
        App* a=current_app; char line[64];
        canvas_set_font(c,FontPrimary); canvas_draw_str(c,2,10,"RADIO TWO");
        canvas_set_font(c,FontSecondary); canvas_draw_str(c,96,10,"READY");
        canvas_draw_line(c,0,13,127,13);
        snprintf(line,sizeof(line),"Preset %u / Profile %u",a->slot+1,a->profile+1); canvas_draw_str(c,2,24,line);
        snprintf(line,sizeof(line),"Text: %.20s",a->quick_text[0]?a->quick_text:"None"); canvas_draw_str(c,2,35,line);
        const char* name=strrchr(a->audio_path,'/'); name=name?name+1:a->audio_path;
        snprintf(line,sizeof(line),"Audio: %.20s",*name?name:"None"); canvas_draw_str(c,2,45,line);
        canvas_draw_str(c,2,55,a->radio_mode==0?"Internal 433.92 MHz":a->radio_mode==1?"External CC1101":a->radio_mode==3?"FM selected":"Driver pending");
        canvas_draw_str(c,2,64,"< Audio  OK Menu  TXT >"); return;
    }
    splash_draw(c);
}
static void splash_draw(Canvas* c) {
    canvas_clear(c);
    canvas_draw_line(c, 12, 23, 34, 5);
    canvas_draw_rframe(c, 4, 23, 55, 34, 3);
    canvas_draw_frame(c, 8, 27, 47, 8);
    for(uint8_t x=10;x<54;x+=4) canvas_draw_line(c,x,28,x,31);
    canvas_draw_line(c,33,28,33,34);
    for(uint8_t y=39;y<54;y+=3) canvas_draw_line(c,9,y,34,y);
    canvas_draw_circle(c,46,43,6);
    canvas_draw_line(c,46,39,48,41);
    canvas_draw_circle(c,46,53,2);
    canvas_set_font(c,FontPrimary);
    canvas_draw_str(c,65,22,"RADIO TWO");
    canvas_set_font(c,FontSecondary);
    canvas_draw_str(c,65,35,APP_VERSION);
    canvas_draw_str(c,65,48,"OK: Start");
    canvas_draw_str(c,65,60,"Dashboard");
}
static bool home_input(InputEvent* e, void* ctx) {
    App* a=ctx;
    if(e->type==InputTypeShort && e->key==InputKeyOk) {
        a->pending_action=a->dashboard?100:101; return true;
    }
    if(!a->dashboard) return false;
    if(e->type==InputTypeShort && e->key==InputKeyRight) {
        a->pending_action=211; return true;
    }
    if(e->type==InputTypeShort && e->key==InputKeyLeft) {a->pending_action=212;return true;}
    if(e->type==InputTypeShort && e->key==InputKeyUp) {a->pending_action=209;return true;}
    if(e->type==InputTypeShort && e->key==InputKeyDown) {a->pending_action=210;return true;}
    return false;
}
static uint32_t back_home(void* ctx) { UNUSED(ctx); return Home; }
static uint32_t back_main(void* ctx) { UNUSED(ctx); return Main; }
static uint32_t back_exit(void* ctx) { UNUSED(ctx); return VIEW_NONE; }
static void notice(App* a, const char* title, const char* body) {
    widget_reset(a->info);
    widget_add_string_element(a->info, 64, 2, AlignCenter, AlignTop, FontPrimary, title);
    widget_add_text_scroll_element(a->info, 2, 16, 124, 46, body);
    view_dispatcher_switch_to_view(a->vd, Info);
}
static void settings_load(App* a) {
    a->radio_mode=0;
    File* f=storage_file_alloc(a->storage);
    uint8_t b[8];
    if(storage_file_open(f,DIR "/settings.bin",FSAM_READ,FSOM_OPEN_EXISTING) &&
       storage_file_size(f)==sizeof(b) && storage_file_read(f,b,sizeof(b))==sizeof(b) &&
       !memcmp(b,"RTS1",4) && b[4]<4 && b[5]<=3 &&
       (b[6]==30 || b[6]==60 || b[6]==90) && b[7]==(uint8_t)(b[4]^b[5]^b[6]^0xA5)) {
        a->radio_mode=b[4]; /* Legacy retry/time fields are ignored. */
    }
    storage_file_close(f); storage_file_free(f);
}
static bool settings_save(App* a) {
    storage_common_mkdir(a->storage,DIR);
    uint8_t b[8]={'R','T','S','1',a->radio_mode,1,30,0};
    b[7]=(uint8_t)(b[4]^b[5]^b[6]^0xA5);
    File* f=storage_file_alloc(a->storage);
    bool ok=storage_file_open(f,DIR "/settings.bin",FSAM_WRITE,FSOM_CREATE_ALWAYS) &&
        storage_file_write(f,b,sizeof(b))==sizeof(b) && storage_file_sync(f);
    ok=storage_file_close(f)&&ok; storage_file_free(f); return ok;
}
static void edited(void* ctx) {
    App* a=ctx;
    a->pending_action=100;
}
static void save(App* a) {
    storage_common_mkdir(a->storage, DIR);
    File* f=storage_file_alloc(a->storage);
    size_t n=strlen(a->message);
    char path[96];
    bool ok=false;
    for(unsigned i=1;i<=999;i++) {
        snprintf(path,sizeof(path),DIR "/message_%03u.txt",i);
        if(storage_common_stat(a->storage,path,NULL)!=FSE_OK) {
            ok=storage_file_open(f,path,FSAM_WRITE,FSOM_CREATE_NEW);
            break;
        }
    }
    if(ok) ok=storage_file_write(f,a->message,n)==n && storage_file_sync(f);
    ok=storage_file_close(f)&&ok; storage_file_free(f);
    notice(a,ok?"Saved":"Save failed",ok?path:"Check your SD card or available filenames.");
}
static bool media_read_at(void* ctx,uint32_t offset,uint8_t* out,size_t size){
    File* file=ctx;
    return storage_file_seek(file,offset,true)&&storage_file_read(file,out,size)==size;
}
static RtMediaKind media_kind(File* file){
    uint8_t header[12];
    uint64_t total=storage_file_size(file);
    size_t n=total<sizeof(header)?(size_t)total:sizeof(header);
    if(!n||!media_read_at(file,0,header,n))return RtMediaUnknown;
    return rt_media_detect(header,n);
}
static bool load_path(App* a, FuriString* path, bool audio, bool quiet) {
    bool loaded=false;
    {
        File* f=storage_file_alloc(a->storage);
        bool ok=storage_file_open(f,furi_string_get_cstr(path),FSAM_READ,FSOM_OPEN_EXISTING);
        if(!ok) { if(!quiet) notice(a,"Open failed","Unable to open selected file."); }
        else if(audio) {
            uint64_t total=storage_file_size(f);
            RtMediaKind kind=media_kind(f);
            if(total>RT_PLAYBACK_MAX_BYTES) {
                if(!quiet)notice(a,"Audio too large","Maximum selection: 108 MB.");
            }else if(!rt_media_allowed(kind,total,false)||furi_string_size(path)>=sizeof(a->audio_path)){
                if(!quiet)notice(a,"Unsupported audio","Select a WAV, native FLAC or MP3 file. Check file and path.");
            }else{
                snprintf(a->audio_path,sizeof(a->audio_path),"%s",furi_string_get_cstr(path));
                loaded=true;
                if(!quiet){
                    RtWave wave;
                    bool direct=kind==RtMediaWav&&rt_wave_parse(media_read_at,f,total,&wave);
                    char summary[144];
                    snprintf(summary,sizeof(summary),"%s: %lu bytes\n%s\n%s",rt_media_name(kind),(unsigned long)total,
                        direct?"Speaker tone preview ready.":"Preview needs PCM sidecar. See README.",
                        rt_media_allowed(kind,total,true)?"File transfer available.":"Not eligible for file transfer.");
                    notice(a,"Audio selected",summary);
                }
            }
        } else {
            uint64_t size=storage_file_size(f);
            if(size>LIMIT) {notice(a,"File too large","Maximum 1000 bytes."); storage_file_close(f); storage_file_free(f); return false;}
            /* Browsing is dispatched after radio cleanup; never overwrite an active frame. */
            if(a->active) {storage_file_close(f); storage_file_free(f); notice(a,"Radio busy","Stop radio before loading text."); return false;}
            char* temp=(char*)a->frame;
            size_t n=(size_t)size;
            if(storage_file_read(f,temp,n)==n && !memchr(temp,0,n)) {
                temp[n]=0; memcpy(a->message,temp,n+1);
                loaded=true; if(!quiet) notice(a,"Message loaded",a->message);
            } else notice(a,"Read failed","Expected a plain text file.");
        }
        storage_file_close(f); storage_file_free(f);
    }
    return loaded;
}
static bool preset_write(App* a,const char* path,const char* value) {
    storage_common_mkdir(a->storage,DIR);
    File* f=storage_file_alloc(a->storage); size_t n=strlen(value);
    bool ok=storage_file_open(f,path,FSAM_WRITE,FSOM_CREATE_ALWAYS) && storage_file_write(f,value,n)==n && storage_file_sync(f);
    ok=storage_file_close(f)&&ok; storage_file_free(f); return ok;
}
static bool preset_read(App* a,const char* path,char* out,size_t cap) {
    File* f=storage_file_alloc(a->storage); bool ok=false;
    if(storage_file_open(f,path,FSAM_READ,FSOM_OPEN_EXISTING)) {
        uint64_t n=storage_file_size(f);
        if(n<cap && storage_file_read(f,out,(size_t)n)==n && !memchr(out,0,(size_t)n)) {out[n]=0;ok=true;}
    }
    storage_file_close(f);storage_file_free(f); if(!ok) out[0]=0;return ok;
}
static void intro_settings_load(App* a) {
    char b[4];
    bool ok=preset_read(a,DIR "/intro.txt",b,sizeof(b));
    a->startup=rt_startup_settings_decode(ok?b:NULL);
}
static bool intro_settings_save(App* a) {
    char b[4];
    rt_startup_settings_encode(a->startup,b);
    return preset_write(a,DIR "/intro.txt",b);
}
static void intro_labels(App* a) {
    submenu_change_item_label(a->radio,13,a->startup.quick_start?"  Quick start: ON":"  Quick start: OFF");
    submenu_change_item_label(a->radio,10,a->startup.animation?"  Startup intro: ON":"  Startup intro: OFF");
    submenu_change_item_label(a->radio,11,a->startup.music?"  Intro music: ON":"  Intro music: OFF");
}
static bool intro_begin(App* a) {
    if(a->intro||a->active||a->audio_playing||a->fm_open||rt_receiver_busy(a->receiver)||
       a->fm_tx.state==FmStarting||a->fm_tx.state==FmOn)return false;
    a->intro=rt_intro_start(a->vd,a->storage,IntroView,splash_draw,a->startup.music);
    if(a->intro)a->dashboard=false;
    return a->intro!=NULL;
}
static bool slot_save(App* a);
static void browse(App* a,bool audio,const char* extension) {
    FuriString* path=furi_string_alloc_set(EXT_PATH(""));
    DialogsFileBrowserOptions opts;
    dialog_file_browser_set_basic_options(&opts,extension,NULL);
    if(dialog_file_browser_show(a->dialogs,path,path,&opts) && load_path(a,path,audio,false)) {
        if(audio) { if(!preset_write(a,DIR "/quick_audio.txt",a->audio_path)) notice(a,"SD save failed","Audio selected for this session only."); }
        else { memcpy(a->quick_text,a->message,strlen(a->message)+1); if(!preset_write(a,DIR "/quick_text.txt",a->quick_text)) notice(a,"SD save failed","Text selected for this session only."); }
        if(!slot_save(a)) notice(a,"SD save failed","Selected for this session. Preset not fully saved.");
    }
    furi_string_free(path);
}
static void presets_load(App* a) {
    preset_read(a,DIR "/quick_text.txt",a->quick_text,sizeof(a->quick_text));
    memcpy(a->message,a->quick_text,strlen(a->quick_text)+1);
    char path[256];
    if(preset_read(a,DIR "/quick_audio.txt",path,sizeof(path)) && path[0]) {
        FuriString* p=furi_string_alloc_set(path); load_path(a,p,true,true); furi_string_free(p);
    }
}
static void slot_path(char* path,size_t cap,uint8_t slot,const char* kind) {
    snprintf(path,cap,DIR "/slot%02u_%s.txt",(unsigned)slot+1,kind);
}
static bool slot_save(App* a) {
    char path[96]; slot_path(path,sizeof(path),a->slot,"text");
    bool ok=preset_write(a,path,a->quick_text);
    slot_path(path,sizeof(path),a->slot,"wav"); return preset_write(a,path,a->audio_path)&&ok;
}
static void slot_load(App* a,uint8_t slot,bool persist) {
    char path[96], wav[256]; a->slot=slot;
    slot_path(path,sizeof(path),slot,"text"); preset_read(a,path,a->quick_text,sizeof(a->quick_text));
    memcpy(a->message,a->quick_text,strlen(a->quick_text)+1);
    slot_path(path,sizeof(path),slot,"wav"); a->audio_path[0]=0;
    if(preset_read(a,path,wav,sizeof(wav)) && wav[0]) {FuriString* p=furi_string_alloc_set(wav);load_path(a,p,true,true);furi_string_free(p);}
    if(persist) {char v[2]={(char)('0'+slot),0}; preset_write(a,DIR "/active_slot.txt",v);}
}
static void profile_action(App* a,uint32_t index) {
    if(index>=6) return;
    char path[96], value[5]; uint8_t slot=index%3;
    snprintf(path,sizeof(path),DIR "/profile%u.txt",(unsigned)slot+1);
    if(index>=3) {
        snprintf(value,sizeof(value),"R%u",(unsigned)a->radio_mode);
        if(!preset_write(a,path,value)) {notice(a,"Save failed","Check SD card.");return;}
    } else {
        if(!preset_read(a,path,value,sizeof(value)) || strlen(value)!=2) {notice(a,"Empty profile","Save current radio settings first.");return;}
        if(value[0]=='R'&&value[1]>='0'&&value[1]<='3')a->radio_mode=value[1]-'0';
        else if(value[0]>='0'&&value[0]<='3'&&value[1]>='1'&&value[1]<='3')a->radio_mode=0; /* old profile */
        else {notice(a,"Invalid profile","Save current radio settings first.");return;}
        if(!settings_save(a)) {notice(a,"Save failed","Settings active for this session.");return;}
    }
    a->profile=slot; char v[2]={(char)('0'+slot),0};
    bool ok=preset_write(a,DIR "/active_profile.txt",v);
    notice(a,ok?"Profile ready":"SD save failed","Radio selection stored. No session time limit.");
}
static void put32(uint8_t* p,uint32_t n) { for(unsigned i=0;i<4;i++) p[i]=(uint8_t)(n>>(8*i)); }
#define RADIO_FREQ 433920000u
static void radio_stop(App* a) {
    rt_receiver_stop_alert(a->receiver);
    a->inbox_listening=false;
    if(a->transfer) {storage_file_close(a->transfer); storage_file_free(a->transfer); a->transfer=NULL;}
    if(a->file_mode && !a->sending && !a->file_done && a->receive_path[0]) storage_common_remove(a->storage,a->receive_path);
    a->file_mode=false; a->receive_path[0]=0;
    if(!a->active) {rt_receiver_release_dual_listener(a->receiver);return;}
    subghz_tx_rx_worker_stop(a->worker);
    subghz_tx_rx_worker_free(a->worker);
    subghz_devices_deinit();
    a->active=false;
    a->worker=NULL;
    rt_receiver_release_dual_listener(a->receiver);
}
/* Low fidelity envelope/zero-crossing speaker preview, not PCM output. */
static void audio_stop(App* a) {
    if(!a->audio_playing) return;
    furi_hal_speaker_stop();
    furi_hal_speaker_release();
    storage_file_close(a->audio_file);
    storage_file_free(a->audio_file);
    a->audio_file=NULL;
    a->audio_playing=false;
}
static void audio_begin(App* a) {
    if(a->active || a->audio_playing || a->fm_open || rt_receiver_busy(a->receiver)) {notice(a,"Radio busy","Stop the current session first.");return;}
    if(!a->audio_path[0]) {notice(a,"No audio","Select a WAV, FLAC or MP3 file first."); return;}
    a->audio_file=storage_file_alloc(a->storage);
    RtWave wave;
    bool opened=storage_file_open(a->audio_file,a->audio_path,FSAM_READ,FSOM_OPEN_EXISTING);
    if(!opened||!rt_media_allowed(media_kind(a->audio_file),storage_file_size(a->audio_file),false)){
        storage_file_close(a->audio_file);storage_file_free(a->audio_file);a->audio_file=NULL;
        notice(a,"Audio unavailable","File missing, unsupported or over 108 MB.");return;
    }
    bool ready=rt_wave_parse(media_read_at,a->audio_file,storage_file_size(a->audio_file),&wave);
    if(!ready){
        storage_file_close(a->audio_file);
        char sidecar[sizeof(a->audio_path)+16];
        snprintf(sidecar,sizeof(sidecar),"%s.preview.wav",a->audio_path);
        ready=storage_file_open(a->audio_file,sidecar,FSAM_READ,FSOM_OPEN_EXISTING)&&
            rt_wave_parse(media_read_at,a->audio_file,storage_file_size(a->audio_file),&wave);
    }
    if(!ready||!storage_file_seek(a->audio_file,wave.offset,true)||!furi_hal_speaker_acquire(100)){
        storage_file_close(a->audio_file);storage_file_free(a->audio_file);a->audio_file=NULL;
        notice(a,"Preview unavailable",ready?"Speaker busy or file error.":"Create .preview.wav on PC (see README).");return;
    }
    a->audio_rate=wave.rate;a->audio_size=wave.bytes;
    a->audio_channels=wave.channels;a->audio_bits=wave.bits;
    a->audio_left=a->audio_size;
    a->audio_playing=true;
    notice(a,"Speaker preview","Approximate tone preview, not PCM. Back: stop.");
}
static void audio_tick(App* a) {
    if(!a->audio_playing) return;
    uint32_t samples=a->audio_rate/20, crossings=0, peak=0, count=0;
    int32_t prev=0;
    uint8_t buf[256];
    uint32_t width=a->audio_bits/8, stride=width*a->audio_channels;
    if(!stride || stride>8) {audio_stop(a); return;}
    while(samples && a->audio_left>=stride) {
        uint32_t n=samples>sizeof(buf)/stride?sizeof(buf)/stride:samples;
        if(n>a->audio_left/stride) n=a->audio_left/stride;
        if(storage_file_read(a->audio_file,buf,n*stride)!=n*stride) {audio_stop(a); notice(a,"Preview ended","File read failed."); return;}
        for(uint32_t i=0;i<n;i++) {
            int32_t v=0;
            for(uint32_t ch=0;ch<a->audio_channels;ch++) {
                const uint8_t* p=buf+i*stride+ch*width;
                v+=width==1?((int32_t)p[0]-128)*256:(int16_t)le16(p+width-2);
            }
            v/=a->audio_channels;
            if(count && ((v<0)!=(prev<0))) crossings++;
            uint32_t mag=v<0?-v:v; if(mag>peak) peak=mag;
            prev=v; count++;
        }
        samples-=n; a->audio_left-=n*stride;
    }
    if(!count) {audio_stop(a); notice(a,"Preview ended","Return to menu to replay."); return;}
    float hz=(float)crossings*a->audio_rate/(2.0f*count);
    if(peak<512 || hz<80 || hz>4000) furi_hal_speaker_stop();
    else furi_hal_speaker_start(hz,0.3f*peak/32768.0f);
}
static uint32_t back_info(void* ctx) {
    UNUSED(ctx);
    App* a=current_app;
    if(a) {a->stop_requested=true;if(a->inbox_listening)return ReceiverMenu;}
    return Main;
}
/* Probe only on explicit request or external text start. No automatic power changes. */
static void radio_probe(App* a) {
    if(a->active || a->audio_playing) {notice(a,"Radio busy","Stop the current session first.");return;}
    subghz_devices_init();
    const SubGhzDevice* d=subghz_devices_get_by_name("cc1101_ext");
    bool connected=d && subghz_devices_is_connect(d);
    subghz_devices_deinit();
    notice(a,"CC1101 check",connected?"External radio detected.\nText mode available.":"External radio not detected.\nCheck board and power.\nInternal mode unchanged.");
}
/* Deliberately on demand: no GPIO use on startup or while other radios run. */
static void fm_probe(App* a) {
    if(a->active || a->audio_playing) {notice(a,"Radio busy","Stop current session.");return;}
    Si4713ProbeResult result=si4713_probe();
    char body[180];
    if(result.code==Si4713ProbeOk) {
        snprintf(body,sizeof(body),
            "Si4713 confirmed\nI2C: 0x%02X\nPart: 0x%02X\nFW: %c.%c\nChip: %c / Lib: %02X\nNo FM transmission.",
            (unsigned)result.address,(unsigned)result.part,
            result.firmware_major>=32 && result.firmware_major<=126?(char)result.firmware_major:'?',
            result.firmware_minor>=32 && result.firmware_minor<=126?(char)result.firmware_minor:'?',
            result.chip_revision>=32 && result.chip_revision<=126?(char)result.chip_revision:'?',
            (unsigned)result.library_id);
        notice(a,"FM identified",body);
        return;
    }
    const char* reason="Unknown error";
    switch(result.code) {
    case Si4713ProbeBusLow: reason="SDA or SCL held low"; break;
    case Si4713ProbeNoAck: reason="No I2C response"; break;
    case Si4713ProbeWriteFailed: reason="ID command failed"; break;
    case Si4713ProbeReadFailed: reason="Read failed"; break;
    case Si4713ProbeTimeout: reason="Chip not ready"; break;
    case Si4713ProbeChipError: reason="Chip reports error"; break;
    case Si4713ProbeWrongPart: reason="Unexpected part ID"; break;
    default: break;
    }
    snprintf(body,sizeof(body),"%s\nAddr: 0x%02X\nStatus: 0x%02X\nPart: 0x%02X\nCheck wiring.",reason,
        (unsigned)result.address,(unsigned)result.status,(unsigned)result.part);
    notice(a,"FM check failed",body);
}
static const char* fm_error_text(uint8_t error) {
    switch(error) {
    case FmErrFrequency: return "Invalid channel";
    case FmErrBus: return "I2C bus held low";
    case FmErrAddress: return "FM chip not found";
    case FmErrWrite: return "I2C write failed";
    case FmErrRead: return "I2C read failed";
    case FmErrChip: return "Chip command error";
    case FmErrTimeout: return "Chip timed out";
    case FmErrPart: return "Wrong chip ID";
    case FmErrVerify: return "Readback mismatch";
    case FmErrLocked: return "FM locked";
    default: return "Unknown error";
    }
}

/* Copy only small model fields; the draw callback never touches the bus.
 * Locking model avoids unsynchronised access from the GUI thread. */
static void fm_refresh(App* a) {
    FmModel next={
        .frequency=a->fm_frequency, .state=a->fm_tx.state,
        .error=a->fm_tx.error, .armed=a->fm_armed, .mode=a->fm_tx.mode,
        .stage=a->fm_tx.stage, .power=a->fm_tx.reported_power, .cap=a->fm_tx.antenna_cap,
        .audio_flags=a->fm_tx.audio_flags, .audio_level=a->fm_tx.audio_level,
        .audio_valid=a->fm_tx.audio_valid,
        .fault_mode=a->fm_tx.fault_mode, .fault_frequency=a->fm_tx.fault_frequency,
        .fault_expected_power=a->fm_tx.fault_expected_power,
        .fault_reported_power=a->fm_tx.fault_reported_power,
        .fault_readback=a->fm_tx.fault_readback, .arm_expired=a->fm_arm_expired,
    };
    bool changed=false;
    with_view_model(a->fm_view,FmModel* m,{
        changed=m->frequency!=next.frequency || m->state!=next.state ||
            m->error!=next.error || m->mode!=next.mode || m->armed!=next.armed ||
            m->stage!=next.stage || m->power!=next.power || m->cap!=next.cap ||
            m->audio_flags!=next.audio_flags || m->audio_level!=next.audio_level ||
            m->audio_valid!=next.audio_valid || m->arm_expired!=next.arm_expired ||
            m->fault_mode!=next.fault_mode || m->fault_frequency!=next.fault_frequency ||
            m->fault_expected_power!=next.fault_expected_power ||
            m->fault_reported_power!=next.fault_reported_power ||
            m->fault_readback!=next.fault_readback;
        if(changed) *m=next;
    },changed);
}
static void fm_draw(Canvas* c, void* model) {
    const FmModel* m=model;
    char line[28];
    canvas_clear(c);
    rt_corner_draw(c,RtMarkKey);
    canvas_set_font(c,FontPrimary);
    const uint8_t shown_mode=m->state==FmFault?m->fault_mode:m->mode;
    canvas_draw_str(c,2,10,shown_mode==FmModeFullRange?"FULL RANGE":shown_mode==FmModeEmergency?"EMERGENCY":shown_mode==FmModeTest?"FM NORMAL":"FM LOCKED");
    canvas_set_font(c,FontSecondary);
    canvas_draw_str_aligned(c,126,10,AlignRight,AlignBottom,
        m->state==FmOn?"TX":m->state==FmStarting?"WAIT":m->state==FmFault?"ERR":"OFF");
    canvas_draw_line(c,0,13,127,13);
    canvas_set_font(c,FontPrimary);
    snprintf(line,sizeof(line),"%u.%u MHz",(unsigned)(m->frequency/100u),(unsigned)((m->frequency%100u)/10u));
    canvas_draw_str_aligned(c,64,27,AlignCenter,AlignBottom,line);
    canvas_set_font(c,FontSecondary);
    if(m->state==FmStarting) {
        canvas_draw_str(c,2,39,si4713_tx_stage_text(m->stage));
        canvas_draw_str(c,2,50,"Checking transmitter");
        canvas_draw_str(c,10,62,"OK / Down: lock");
    } else if(m->state==FmOn) {
        snprintf(line,sizeof(line),"RF:%u Cap:%u CONT",(unsigned)m->power,(unsigned)m->cap);
        canvas_draw_str(c,2,39,line);
        if(m->audio_valid) {
            snprintf(line,sizeof(line),"In:%d dBFS%s",(int)m->audio_level,
                (m->audio_flags&4u)?" OVER":"");
            canvas_draw_str(c,2,50,line);
        } else canvas_draw_str(c,2,50,"Reading audio input");
        canvas_draw_str(c,10,62,"OK / Down: lock");
    } else if(m->armed) {
        canvas_draw_str(c,2,39,m->mode==FmModeFullRange?"Shielded bench only":"Shielded / authorized");
        canvas_draw_str(c,2,50,m->mode==FmModeFullRange?"115 dBuV; until stop":"Continuous; OK stop");
        canvas_draw_str(c,10,62,"OK: start  Down: lock");
    } else if(m->state==FmFault) {
        canvas_draw_str(c,2,39,fm_error_text(m->error));
        if(m->fault_readback && m->fault_frequency!=m->frequency) {
            snprintf(line,sizeof(line),"Got %u.%02u MHz",(unsigned)(m->fault_frequency/100u),(unsigned)(m->fault_frequency%100u));
        } else if(m->fault_readback) {
            snprintf(line,sizeof(line),"Req %u Got %u",(unsigned)m->fault_expected_power,(unsigned)m->fault_reported_power);
        } else snprintf(line,sizeof(line),"At: %s",si4713_tx_stage_text(m->stage));
        canvas_draw_str(c,2,50,line);
        canvas_draw_str(c,10,62,"Locked; Back: exit");
    } else if(m->mode==FmModeLocked) {
        canvas_draw_str(c,2,39,m->arm_expired?"Arm expired; locked":"FM transmit disabled");
        canvas_draw_str(c,2,50,"L/R: pick channel");
        canvas_draw_str(c,10,62,"Up: mode  Back: exit");
    } else {
        canvas_draw_str(c,2,39,m->mode==FmModeFullRange?"Shielded bench only":m->mode==FmModeEmergency?"Manual single channel":"3.5m target (untested)");
        canvas_draw_str(c,2,50,m->mode==FmModeTest?"L/R tune; OK arm":"L/R: tune  OK: arm");
        canvas_draw_str(c,10,62,m->mode==FmModeFullRange?"Up / Down: lock":"Up: mode Down: lock");
    }
}
static void fm_queue_action(App* a,FmAction action) {
    const bool running=a->fm_tx.state==FmStarting || a->fm_tx.state==FmOn;
    a->fm_pending_action=fm_action_push(a->fm_pending_action,action,running);
}
static bool fm_input(InputEvent* e,void* ctx) {
    App* a=ctx;
    if(e->type==InputTypeShort && e->key==InputKeyUp) {
        fm_queue_action(a,FmActionMode);return true;
    }
    if(e->type==InputTypeShort && e->key==InputKeyDown) {
        fm_queue_action(a,FmActionLock);return true;
    }
    if(e->type==InputTypeShort && e->key==InputKeyOk) {
        fm_queue_action(a,FmActionOk);return true;
    }
    if(e->type==InputTypeShort || e->type==InputTypeRepeat) {
        if(e->key==InputKeyLeft) {fm_queue_action(a,FmActionLeft);return true;}
        if(e->key==InputKeyRight) {fm_queue_action(a,FmActionRight);return true;}
    }
    return false;
}
static void fm_close(void* ctx) {
    App* a=ctx;
    /* On every view exit, not just Back, disarm and reset. */
    a->fm_open=false;
    a->fm_armed=false;
    a->fm_arm_expired=false;
    a->fm_pending_action=FmActionNone;
    si4713_tx_stop(&a->fm_tx);
}
static void fm_open_view(App* a, uint8_t mode) {
    if(a->active || a->audio_playing) {notice(a,"Radio busy","Stop current session.");return;}
    si4713_tx_select_mode(&a->fm_tx,mode);
    a->fm_open=true;
    a->fm_armed=false;
    a->fm_arm_expired=false;
    a->fm_pending_action=FmActionNone;
    fm_refresh(a);
    view_dispatcher_switch_to_view(a->vd,FmView);
}
static void fm_action(App* a,FmAction action) {
    if(!a->fm_open || action==FmActionNone) return;
    uint32_t now=furi_get_tick();
    /* A late second OK must not extend or revive an expired arm window. */
    if(a->fm_armed && now-a->fm_arm_at>=furi_ms_to_ticks(10000u)) {
        a->fm_armed=false;
        a->fm_arm_expired=true;
        si4713_tx_stop(&a->fm_tx);
        if(action==FmActionOk) {fm_refresh(a);return;}
    }
    bool running=a->fm_tx.state==FmStarting || a->fm_tx.state==FmOn;
    if(action!=FmActionOk || a->fm_tx.mode!=FmModeLocked) a->fm_arm_expired=false;
    if(action==FmActionLock || (running && (action==FmActionOk || action==FmActionMode))) {
        a->fm_armed=false;
        si4713_tx_stop(&a->fm_tx);
    } else if(running) {
        /* No retuning or mode escalation during RF activity. */
    } else if(action==FmActionMode) {
        a->fm_armed=false;
        /* Full Range may only be entered through its dedicated menu,
         * never via the ordinary mode cycle. Up exits it to locked. */
        uint8_t mode=si4713_tx_next_normal_mode(a->fm_tx.mode);
        si4713_tx_select_mode(&a->fm_tx,mode);
    } else if(action==FmActionOk) {
        if(si4713_tx_mode_allows(a->fm_tx.mode)) {
            if(a->fm_armed && now-a->fm_arm_at<furi_ms_to_ticks(10000u)) {
                a->fm_armed=false;
                if(!a->active && !a->audio_playing) si4713_tx_begin(&a->fm_tx,a->fm_frequency,now);
            } else {
                a->fm_armed=true;a->fm_arm_at=now;
            }
        }
    } else {
        a->fm_armed=false;
        /* Changing frequency does not change the selected mode. */
        si4713_tx_select_mode(&a->fm_tx,a->fm_tx.mode);
        if(action==FmActionLeft) a->fm_frequency=a->fm_frequency>FM_MIN_FREQ?a->fm_frequency-FM_STEP_FREQ:FM_MAX_FREQ;
        else if(action==FmActionRight) a->fm_frequency=a->fm_frequency<FM_MAX_FREQ?a->fm_frequency+FM_STEP_FREQ:FM_MIN_FREQ;
    }
    fm_refresh(a);
}
static void fm_tick(App* a,uint32_t now) {
    if(!a->fm_open) return;
    if(a->fm_armed && now-a->fm_arm_at>=furi_ms_to_ticks(10000u)) {
        a->fm_armed=false;
        a->fm_arm_expired=true;
        si4713_tx_stop(&a->fm_tx);
    }
    if(a->active || a->audio_playing) {
        a->fm_armed=false;
        si4713_tx_stop(&a->fm_tx);
    } else si4713_tx_tick(&a->fm_tx,now);
    fm_refresh(a);
}

static void radio_begin_ex(App* a, bool send, bool inbox, bool inbox_external, bool inbox_dual) {
    if(a->active || a->audio_playing || a->fm_open || rt_receiver_busy(a->receiver)) {notice(a,"Radio busy","Stop the current session first.");return;}
    const uint8_t radio_mode=inbox?(inbox_external?1:0):a->radio_mode;
    if(radio_mode==3) {notice(a,"FM mode","Open FM control.\nText uses CC1101.");return;}
    if(radio_mode>1) {notice(a,"Driver pending","Select internal or external CC1101 for text."); return;}
    size_t n=strlen(a->message);
    if(send && !n) {notice(a,"Empty message","Create or load text first."); return;}
    if(inbox_dual&&!rt_receiver_hold_dual_listener(a->receiver)){notice(a,"Dual radio check","NRF24 power-down could not be verified.");return;}
    subghz_devices_init();
    const SubGhzDevice* device=subghz_devices_get_by_name(radio_mode==1?"cc1101_ext":"cc1101_int");
    if(radio_mode==1 && (!device || !subghz_devices_is_connect(device))) {
        subghz_devices_deinit();rt_receiver_release_dual_listener(a->receiver);
        notice(a,"Radio not found","External CC1101 not detected.\nCheck board and power.");return;
    }
    a->worker=subghz_tx_rx_worker_alloc();
    if(!device || !subghz_tx_rx_worker_start(a->worker,device,RADIO_FREQ)) {
        subghz_tx_rx_worker_free(a->worker); a->worker=NULL; subghz_devices_deinit();rt_receiver_release_dual_listener(a->receiver);
        notice(a,"Radio unavailable","Check firmware and regional restrictions."); return;
    }
    a->active=true; a->sending=send; a->inbox_listening=inbox; a->inbox_notified=false; a->last_send=furi_get_tick();
    a->sent=0; a->received=0; a->expected=0; a->last_rx=a->last_send;
    a->waiting_ack=false; a->ack_pending=false; a->ack_received=0;
    if(send) {
        a->expected=rt_text_encode(a->frame,a->message,n);
        if(!a->expected) {radio_stop(a);notice(a,"Invalid message","Expected 1-1000 text bytes.");return;}
        a->checksum=le32(a->frame+a->expected-4);
    }
    char status[100]; snprintf(status,sizeof(status),"%s CC1101\n433.92 MHz\nNo session limit\nBack: stop",radio_mode==1?"External":"Internal");
    if(inbox) notice(a,"Message listener",inbox_external?"External 433.92 MHz\nWaits until Back.\nNew text: tone/vibrate.\nSends receipt packets.":"Internal 433.92 MHz\nWaits until Back.\nNew text: tone/vibrate.\nSends receipt packets.");
    else notice(a,send?"Sending":"Receiving",status);
}
static void radio_begin(App* a,bool send){radio_begin_ex(a,send,false,false,false);}
static void inbox_start(void* ctx,bool external,bool dual){radio_begin_ex((App*)ctx,false,true,external,dual);}
/* Fixed 32-byte records: magic, type, session, offset, length, 14 data bytes, CRC. */
#define FILE_DATA 14u
static void file_packet(uint8_t* p,uint8_t type,uint32_t id,uint32_t offset,const uint8_t* data,uint8_t n) {
    memset(p,0,32); memcpy(p,"RA5",3); p[3]=type; put32(p+4,id); put32(p+8,offset); p[12]=n;
    if(n) memcpy(p+13,data,n);
    put32(p+28,rt_crc32(p,28));
}
static void file_progress(App* a) {
    char b[128]; uint32_t elapsed=(furi_get_tick()-a->file_begin_tick)/furi_ms_to_ticks(1000);
    snprintf(b,sizeof(b),"%lu%%  %lu / %lu B\nElapsed: %lu s\nBack: cancel",(unsigned long)(a->file_size?100*a->file_pos/a->file_size:0),(unsigned long)a->file_pos,(unsigned long)a->file_size,(unsigned long)elapsed);
    notice(a,a->sending?"Sending audio":"Receiving audio",b);
}
static void file_begin(App* a,bool send) {
    if(a->active || a->audio_playing || a->fm_open || rt_receiver_busy(a->receiver)) {notice(a,"Radio busy","Stop the current session first.");return;}
    if(a->radio_mode!=0) {notice(a,"Radio disabled","Select Internal Sub-GHz first.");return;}
    if(send && !a->audio_path[0]) {notice(a,"No audio","Select / pin WAV or FLAC first.");return;}
    a->file_mode=true; a->sending=send; a->file_done=false; a->file_wait=false; a->fill=0; a->file_kind=RtMediaUnknown; a->file_pos=0; a->file_size=0; a->receive_path[0]=0;
    if(send) {
        a->transfer=storage_file_alloc(a->storage);
        if(!storage_file_open(a->transfer,a->audio_path,FSAM_READ,FSOM_OPEN_EXISTING)){
            radio_stop(a);notice(a,"File unavailable","Unable to open audio.");return;
        }
        a->file_kind=media_kind(a->transfer);
        uint64_t total=storage_file_size(a->transfer);
        if(!rt_media_allowed(a->file_kind,total,true)||!storage_file_seek(a->transfer,0,true)){
            radio_stop(a);notice(a,"Cannot transfer","WAV or FLAC only. Maximum 1.69 MB.");return;
        }
        a->file_size=(uint32_t)total; a->file_id=furi_get_tick();
        file_packet(a->packet,1,a->file_id,a->file_size,NULL,0);
        a->packet[13]=a->file_kind==RtMediaFlac?1:0;
        put32(a->packet+28,rt_crc32(a->packet,28));
    }
    subghz_devices_init(); const SubGhzDevice* d=subghz_devices_get_by_name("cc1101_int"); a->worker=subghz_tx_rx_worker_alloc();
    if(!d || !subghz_tx_rx_worker_start(a->worker,d,RADIO_FREQ)) {subghz_tx_rx_worker_free(a->worker);a->worker=NULL;subghz_devices_deinit();radio_stop(a);notice(a,"Radio unavailable","Check firmware and region.");return;}
    a->active=true; a->file_tick=a->file_begin_tick=furi_get_tick();
    notice(a,send?"Sending audio":"Receive audio",send?"Waiting for receiver. Back: cancel":"Waiting for sender. Back: cancel");
}
static void file_fail(App* a,const char* reason) {radio_stop(a);notice(a,"Transfer stopped",reason);}
static void file_tick(App* a) {
    uint32_t now=furi_get_tick();
    unsigned budget=128;
    while(budget-- && subghz_tx_rx_worker_available(a->worker)) {
        uint8_t b; if(subghz_tx_rx_worker_read(a->worker,&b,1)!=1) break;
        if(a->fill<3 && b!=(uint8_t)"RA5"[a->fill]) {a->fill=b=='R'?1:0;if(a->fill)a->incoming[0]=b;continue;}
        a->incoming[a->fill++]=b; if(a->fill<32)continue; a->fill=0;
        uint8_t* p=a->incoming; uint8_t type=p[3], n=p[12]; uint32_t id=le32(p+4), off=le32(p+8);
        if(n>FILE_DATA || rt_crc32(p,28)!=le32(p+28))continue;
        if(a->sending) {
            if(type!=4 || n!=0 || id!=a->file_id || !a->file_wait || off!=le32(a->packet+8) || p[13]!=a->packet[3])continue;
            a->file_wait=false;
            if(a->packet[3]==3){radio_stop(a);notice(a,"Audio delivered","Receiver confirmed all bytes.");return;}
            if(a->packet[3]==2)a->file_pos+=a->packet[12];
            if(a->file_pos==a->file_size)file_packet(a->packet,3,a->file_id,a->file_pos,NULL,0);
            else {uint8_t data[FILE_DATA]; uint32_t left=a->file_size-a->file_pos; uint8_t len=left>FILE_DATA?FILE_DATA:left;
                if(storage_file_read(a->transfer,data,len)!=len){file_fail(a,"SD read failed.");return;}
                file_packet(a->packet,2,a->file_id,a->file_pos,data,len);}
            if(a->file_pos%140==0 || a->file_pos==a->file_size)file_progress(a);
        } else {
            bool ack=false;
            RtMediaKind announced=rt_file_kind(p[13]);
            if(type==1 && n==0 && rt_media_allowed(announced,off,true)) {
                if(!a->transfer && (!a->file_done || id!=a->file_id)) {
                    a->file_done=false;a->receive_path[0]=0;
                    storage_common_mkdir(a->storage,DIR); a->transfer=storage_file_alloc(a->storage);
                    bool opened=false; for(unsigned i=1;i<=999;i++){
                        snprintf(a->receive_path,sizeof(a->receive_path),DIR "/received_%03u.%s",i,announced==RtMediaFlac?"flac":"wav");
                        if(storage_common_stat(a->storage,a->receive_path,NULL)!=FSE_OK){opened=storage_file_open(a->transfer,a->receive_path,FSAM_WRITE,FSOM_CREATE_NEW);break;}
                    }
                    if(!opened){a->receive_path[0]=0;file_fail(a,"Cannot create receive file.");return;}
                    a->file_id=id;a->file_size=off;a->file_pos=0;a->file_begin_tick=now;a->file_kind=announced;
                }
                ack=id==a->file_id && off==a->file_size && announced==a->file_kind;
            } else if(id==a->file_id && a->file_size && type==2 && n && off<=a->file_size && n<=a->file_size-off) {
                if(a->transfer && off==a->file_pos){if(off==0&&rt_media_detect(p+13,n)!=a->file_kind){file_fail(a,"Incorrect audio header.");return;}if(storage_file_write(a->transfer,p+13,n)!=n){file_fail(a,"SD write failed.");return;}a->file_pos+=n; if(a->file_pos%140==0 || a->file_pos==a->file_size)file_progress(a);}
                ack=off+n<=a->file_pos;
            } else if(id==a->file_id && type==3 && n==0 && off==a->file_size && a->file_size && a->file_pos==off) {
                if(a->transfer){
                    bool saved=storage_file_sync(a->transfer);
                    saved=storage_file_close(a->transfer)&&saved;
                    storage_file_free(a->transfer);a->transfer=NULL;
                    if(!saved){file_fail(a,"SD finalization failed.");return;}
                    a->file_done=true;notice(a,"Audio saved",a->receive_path);
                }ack=a->file_done;
            }
            if(ack){uint8_t reply[32];file_packet(reply,4,id,off,NULL,0);reply[13]=type;put32(reply+28,rt_crc32(reply,28));subghz_tx_rx_worker_write(a->worker,reply,32);}
        }
    }
    if(a->sending && rt_retry_due(now,a->file_tick,furi_ms_to_ticks(a->file_wait?1500:250)) &&
       subghz_tx_rx_worker_write(a->worker,a->packet,32)){
        a->file_wait=true;a->file_tick=now; /* No retry count or elapsed-session cutoff. */
    }
}
static void radio_select(void* ctx,uint32_t index);
static void select_main(void* ctx,uint32_t index);
static void radio_tick(void* ctx) {
    App* a=ctx;
    if(a->intro){
        if(rt_intro_done(a->intro)){
            // A skip gesture (or manual replay with quick start active)
            // opens the dashboard without an additional splash-screen press.
            a->dashboard=a->startup.quick_start||rt_intro_skipped(a->intro);
            view_dispatcher_switch_to_view(a->vd,Home);
            rt_intro_free(a->intro);a->intro=NULL;
        }
        return;
    }
    if(a->stop_requested) {
        a->stop_requested=false; a->pending_action=0; a->fm_armed=false; a->fm_pending_action=FmActionNone;
        radio_stop(a); audio_stop(a); si4713_tx_stop(&a->fm_tx);
    }
    /* A latched FM stop cannot be overwritten by tuning or menu inputs. */
    const FmAction fm_pending=fm_action_take(&a->fm_pending_action);
    if(fm_pending!=FmActionNone) fm_action(a,fm_pending);
    uint32_t action=a->pending_action; a->pending_action=0;
    if(action==101) {a->dashboard=true; view_dispatcher_switch_to_view(a->vd,Main); view_dispatcher_switch_to_view(a->vd,Home);}
    else if(action>=400 && action<410) {slot_load(a,action-400,true);view_dispatcher_switch_to_view(a->vd,Home);}
    else if(action==410) notice(a,slot_save(a)?"Preset saved":"Save failed","Current pinned text and audio saved to active slot.");
    else if(action>=500 && action<506) profile_action(a,action-500);
    else if(action==100) view_dispatcher_switch_to_view(a->vd,Main);
    else if(action>=200 && action<225) select_main(a,action-200);
    else if(action>=300 && action<314) radio_select(a,action-300);
    fm_tick(a,furi_get_tick());
    rt_receiver_tick(a->receiver,furi_get_tick());
    uint32_t sample_now=furi_get_tick();
    if(sample_now-a->heap_sample_tick>=furi_ms_to_ticks(1000)) {
        a->heap_sample_tick=sample_now;
        uint32_t free_now=(uint32_t)memmgr_get_free_heap();
        if(free_now<a->heap_low) a->heap_low=free_now;
    }
    audio_tick(a);
    if(!a->active) return;
    if(a->file_mode){file_tick(a);return;}
    uint32_t now=furi_get_tick();
    if(a->ack_pending) {
        if(now-a->last_send>=furi_ms_to_ticks(500)) {
            a->ack_pending=false; a->received=0; a->expected=0; notice(a,"Received message",a->message);
        }
        return;
    }
    if(a->waiting_ack) {
        unsigned budget=128;
        while(budget-- && subghz_tx_rx_worker_available(a->worker)) {
            uint8_t b;
            if(subghz_tx_rx_worker_read(a->worker,&b,1)!=1) break;
            if(a->ack_received<4 && b!=(uint8_t)"ACK4"[a->ack_received]) {
                a->ack_received=(b=='A')?1:0; if(a->ack_received) a->ack[0]=b; continue;
            }
            a->ack[a->ack_received++]=b;
            if(a->ack_received==8) {
                if(le32(a->ack+4)==a->checksum) { radio_stop(a); notice(a,"Delivered","Receiver confirmed checksum."); return; }
                a->ack_received=0;
            }
        }
        if(rt_retry_due(now,a->ack_start,furi_ms_to_ticks(3000))){
            a->sent=0;a->waiting_ack=false;a->ack_received=0;a->last_send=now;
            notice(a,"Retrying","No receipt yet. Back: stop");
        }
        return;
    }
    if(a->sending) {
        if(now-a->last_send<furi_ms_to_ticks(250)) return;
        if(a->sent==a->expected) {
            a->waiting_ack=true; a->ack_start=now; notice(a,"Waiting for receipt","Back: stop\nWaiting for receiver confirmation."); return;
        }
        size_t n=a->expected-a->sent; if(n>32) n=32;
        if(subghz_tx_rx_worker_write(a->worker,a->frame+a->sent,n)) {
            a->sent+=n; a->last_send=now;
            if(a->sent%128==0 || a->sent==a->expected) {
                char status[100]; snprintf(status,sizeof(status),"Queued %u / %u bytes\nBack: stop",(unsigned)a->sent,(unsigned)a->expected);
                notice(a,"Sending",status);
            }
        }
    } else {
        unsigned budget=128;
        /* A lost packet tail must not absorb the next full retry. Existing
         * sender spaces chunks by 250 ms and waits 3 s before retrying. */
        rt_text_expire(&a->received,&a->expected,now,a->last_rx,furi_ms_to_ticks(2000));
        while(budget-- && subghz_tx_rx_worker_available(a->worker)) {
            uint8_t b;
            if(subghz_tx_rx_worker_read(a->worker,&b,1)!=1) break;
            a->last_rx=now;
            if(rt_text_feed(a->frame,&a->received,&a->expected,b)) {
                size_t n=a->expected-10;
                memcpy(a->message,a->frame+6,n); a->message[n]=0;
                const uint32_t message_crc=le32(a->frame+6+n);
                if(a->inbox_listening && rt_rx_notify_new(a->inbox_notified,a->inbox_crc,message_crc,now,a->inbox_at,furi_ms_to_ticks(10000))){
                    a->inbox_notified=true;a->inbox_crc=message_crc;a->inbox_at=now;
                    rt_receiver_packet_alert(a->receiver,now);
                    NotificationApp* notifications=furi_record_open(RECORD_NOTIFICATION);
                    notification_message(notifications,&sequence_single_vibro);
                    furi_record_close(RECORD_NOTIFICATION);
                }
                memcpy(a->ack,"ACK4",4); put32(a->ack+4,message_crc);
                if(subghz_tx_rx_worker_write(a->worker,a->ack,8)) { a->ack_pending=true; a->last_send=now; notice(a,"Confirming","Message validated."); }
                else { a->received=0; a->expected=0; notice(a,"Received; ACK busy",a->message); }
                return;
            }
        }
    }
}
static void radio_select(void* ctx,uint32_t index) {
    App* a=ctx;
    static const char* const modes[]={"Internal CC1101","External CC1101","NRF24","CJMCU-4713 FM"};
    if(index==10||index==11||index==13){
        if(index==10)a->startup.animation=!a->startup.animation;
        else if(index==11)a->startup.music=!a->startup.music;
        else a->startup.quick_start=!a->startup.quick_start;
        intro_labels(a);
        if(!intro_settings_save(a))notice(a,"SD save failed","Intro setting changed for this session only.");
        return;
    }
    if(index==12){
        if(!intro_begin(a))notice(a,"Intro unavailable","Check SD assets or stop the current session.");
        return;
    }
    if(index==7) {radio_probe(a);return;}
    if(index==8) {fm_probe(a);return;}
    if(index==9) {fm_open_view(a,FmModeLocked);return;}
    if(index==2) {notice(a,"NRF24 receive","Use Receiver menu.\nPINGEQUA dual board.\nNo NRF24 TX mode.");return;}
    if(index<4) a->radio_mode=index;
    else if(index==4||index==5) {notice(a,"Session duration","No session timer. Back stops radio. Successful sends finish.");return;}
    else if(index==6) {a->radio_mode=0;}
    else return;
    bool ok=settings_save(a);
    char status[180];
    snprintf(status,sizeof(status),"%s\nNo session limit\n%s%s",modes[a->radio_mode],ok?"Saved":"SD save failed",a->radio_mode==1?"\nText only; check board":a->radio_mode==3?"\nUse FM control":a->radio_mode>1?"\nDriver pending":"");
    notice(a,"Radio settings",status);
}
static void select_main(void* ctx,uint32_t index) {
    App* a=ctx;
    switch(index) {
    case 22:
        if(a->active || a->audio_playing || a->fm_open){notice(a,"Radio busy","Stop current session.");break;}
        if(!a->receiver)a->receiver=rt_receiver_alloc(a->vd,a->storage,ReceiverMenu,ReceiverMeasure,ReceiverPresets,Main,inbox_start,a);
        if(a->receiver)rt_receiver_open(a->receiver);
        else notice(a,"Receiver unavailable","Not enough memory.");
        break;
    case 19: fm_open_view(a,FmModeLocked); break;
    case 20: fm_open_view(a,FmModeEmergency); break;
    case 21: fm_open_view(a,FmModeFullRange); break;
    case 18: {
        uint32_t free_now=(uint32_t)memmgr_get_free_heap();
        if(free_now<a->heap_low) a->heap_low=free_now;
        char status[192];
        snprintf(status,sizeof(status),"Free heap: %lu B\nSampled low: %lu B\nUptime: %lu s\nApp state: %lu B\nRadio mode: %u\nRadio: %s",(unsigned long)free_now,(unsigned long)a->heap_low,(unsigned long)((furi_get_tick()-a->session_start)/furi_ms_to_ticks(1000)),(unsigned long)sizeof(App),(unsigned)a->radio_mode,((a->active || a->fm_tx.state==FmStarting || a->fm_tx.state==FmOn)?"Active":"Idle"));
        notice(a,"Diagnostics",status); break;
    }
    case 0:
        text_input_set_result_callback(a->edit,edited,a,a->message,sizeof(a->message),false);
        view_dispatcher_switch_to_view(a->vd,Edit); break;
    case 1: browse(a,false,".txt"); break;
    case 2: browse(a,true,".wav"); break;
    case 23: browse(a,true,".flac"); break;
    case 24: browse(a,true,".mp3"); break;
    case 3: save(a); break;
    case 4: notice(a,"Message preview",a->message[0]?a->message:"No message yet."); break;
    case 5: view_dispatcher_switch_to_view(a->vd,Radio); break;
    case 7: notice(a,"Selected audio",a->audio_path[0]?a->audio_path:"No audio selected."); break;
    case 6:
        notice(a,"Radio Two " APP_VERSION,
            "Developed by\n"
            "TuringMindset\n\n"
            "Supported external\n"
            "hardware:\n"
            "CJMCU-4713 (SI4713)\n"
            "FM TX / level meter\n\n"
            "External CC1101\n"
            "Sub-GHz TX / RX\n\n"
            "PINGEQUA Extra-7\n"
            "CC1101 + NRF24L01+\n"
            "2.4 GHz RX only\n\n"
            "Optional SI4703\n"
            "FM audio tuner\n\n"
            "Special thanks to\n"
            "friends and the\n"
            "developers of the\n"
            "Flipper Zero.\n\n"
            "Built-in CC1101\n"
            "also supported.\n"
            "Verify board pinout.\n"
            "Board tests pending.\n"
            "Follow local RF rules.\n"
            "Not an emergency\n"
            "service.\n\n"
            "(C) 2026 TuringMindset\n"
            "GNU GPLv3 only\n"
            "Redistribute under\n"
            "GPLv3. See LICENSE\n"
            "in source package.\n"
            "No warranty; liability\n"
            "limited as law permits.\n"
            "Back: return");
        break;
    case 8: radio_begin(a,true); break;
    case 9: radio_begin(a,false); break;
    case 10: audio_begin(a); break;
    case 11: if(!a->quick_text[0]) {notice(a,"No preset","Load a text file or pin current text first.");break;} memcpy(a->message,a->quick_text,strlen(a->quick_text)+1); radio_begin(a,true); break;
    case 12: file_begin(a,true); break;
    case 15: file_begin(a,false); break;
    case 16: view_dispatcher_switch_to_view(a->vd,Library); break;
    case 17: view_dispatcher_switch_to_view(a->vd,Profiles); break;
    case 13: if(!a->message[0]) {notice(a,"Empty message","Create or load text first.");break;} memcpy(a->quick_text,a->message,strlen(a->message)+1); notice(a,(preset_write(a,DIR "/quick_text.txt",a->quick_text)&&slot_save(a))?"Quick text saved":"SD save failed",a->quick_text); break;
    case 14: notice(a,"Quick text preset",a->quick_text[0]?a->quick_text:"No preset selected."); break;
    }
}
static void queue_library(void* ctx,uint32_t index) { ((App*)ctx)->pending_action=400+index; }
static void queue_profile(void* ctx,uint32_t index) { ((App*)ctx)->pending_action=500+index; }
static void queue_main(void* ctx,uint32_t index) { ((App*)ctx)->pending_action=200+index; }
static void queue_radio(void* ctx,uint32_t index) { ((App*)ctx)->pending_action=300+index; }
int32_t radio_two_app(void* p) {
    UNUSED(p);
    App* a=calloc(1,sizeof(App));
    if(!a) return -1;
    current_app=a;
    a->fm_frequency=FM_MIN_FREQ;
    a->session_start=furi_get_tick();
    a->heap_sample_tick=a->session_start;
    a->heap_low=(uint32_t)memmgr_get_free_heap();
    FURI_LOG_I("RadioTwo", "Startup: storage");
    a->storage=furi_record_open(RECORD_STORAGE);
    settings_load(a);
    intro_settings_load(a);
    char active[2];
    if(preset_read(a,DIR "/active_slot.txt",active,sizeof(active)) && active[0]>='0' && active[0]<='9') slot_load(a,active[0]-'0',false);
    else {presets_load(a); if(slot_save(a)) preset_write(a,DIR "/active_slot.txt","0");}
    if(preset_read(a,DIR "/active_profile.txt",active,sizeof(active)) && active[0]>='0' && active[0]<='2') a->profile=active[0]-'0';
    a->dialogs=furi_record_open(RECORD_DIALOGS);
    Gui* gui=furi_record_open(RECORD_GUI);
    a->vd=view_dispatcher_alloc();
    view_dispatcher_enable_queue(a->vd);
    FURI_LOG_I("RadioTwo", "Startup: home view");
    a->home=view_alloc();
    view_allocate_model(a->home, ViewModelTypeLockFree, sizeof(uint8_t));
    view_set_context(a->home,a);
    view_set_draw_callback(a->home,home_draw);
    view_set_input_callback(a->home,home_input);
    view_set_previous_callback(a->home,back_exit);
    a->fm_view=view_alloc();
    view_allocate_model(a->fm_view, ViewModelTypeLocking, sizeof(FmModel));
    with_view_model(a->fm_view,FmModel* m,{memset(m,0,sizeof(*m));},false);
    view_set_context(a->fm_view,a);
    view_set_draw_callback(a->fm_view,fm_draw);
    view_set_input_callback(a->fm_view,fm_input);
    view_set_exit_callback(a->fm_view,fm_close);
    view_set_previous_callback(a->fm_view,back_main);
    view_dispatcher_add_view(a->vd,FmView,a->fm_view);
    FURI_LOG_I("RadioTwo", "Startup: menus");
    a->library=submenu_alloc(); a->profiles=submenu_alloc(); a->menu=submenu_alloc(); a->radio=submenu_alloc(); a->edit=text_input_alloc(); a->info=widget_alloc();
    submenu_set_header(a->menu,"Radio Two");
    static const char* const labels[]={"Create / edit message","Load / pin text file","Select / pin WAV","Save message","Preview message","Radio settings","About","Selected audio","Send current text","Receive text","Tone preview","Quick send text","Send audio (internal)","Pin current text","View pinned text","Receive audio","Message library","Radio profiles","Diagnostics","FM control","Emergency FM","Full Range (bench)","Receiver","Select / pin FLAC","Select / pin MP3"};
    static const uint8_t order[]={19,20,21,22,11,12,16,17,9,10,0,1,13,2,23,24,14,7,4,3,5,8,15,18,6};
    for(uint32_t i=0;i<sizeof(order);i++) submenu_add_item(a->menu,labels[order[i]],order[i],queue_main,a);
    submenu_set_header(a->library,"Message library");
    static const char* const slots[]={"Load preset 1","Load preset 2","Load preset 3","Load preset 4","Load preset 5","Load preset 6","Load preset 7","Load preset 8","Load preset 9","Load preset 10"};
    submenu_add_item(a->library,"Save active preset",10,queue_library,a);
    for(uint32_t i=0;i<10;i++) submenu_add_item(a->library,slots[i],i,queue_library,a);
    submenu_set_header(a->profiles,"Radio profiles");
    static const char* const profiles[]={"Load profile 1","Load profile 2","Load profile 3","Save profile 1","Save profile 2","Save profile 3"};
    for(uint32_t i=0;i<6;i++) submenu_add_item(a->profiles,profiles[i],i,queue_profile,a);
    view_set_previous_callback(submenu_get_view(a->library),back_main);
    view_set_previous_callback(submenu_get_view(a->profiles),back_main);
    view_dispatcher_add_view(a->vd,Library,submenu_get_view(a->library));
    view_dispatcher_add_view(a->vd,Profiles,submenu_get_view(a->profiles));
    submenu_set_header(a->radio,"Radio settings");
    submenu_add_item(a->radio,"  Quick start",13,queue_radio,a);
    submenu_add_item(a->radio,"  Internal Sub-GHz",0,queue_radio,a);
    submenu_add_item(a->radio,"  External CC1101",1,queue_radio,a);
    submenu_add_item(a->radio,"  NRF24 receiver",2,queue_radio,a);
    submenu_add_item(a->radio,"  CJMCU-4713 FM",3,queue_radio,a);
    submenu_add_item(a->radio,"  Session: unlimited",5,queue_radio,a);
    submenu_add_item(a->radio,"  Reset settings",6,queue_radio,a);
    submenu_add_item(a->radio,"  Check ext CC1101",7,queue_radio,a);
    submenu_add_item(a->radio,"  Check FM chip",8,queue_radio,a);
    submenu_add_item(a->radio,"  FM control",9,queue_radio,a);
    submenu_add_item(a->radio,"  Startup intro",10,queue_radio,a);
    submenu_add_item(a->radio,"  Intro music",11,queue_radio,a);
    submenu_add_item(a->radio,"  Replay intro",12,queue_radio,a);
    intro_labels(a);
    text_input_set_header_text(a->edit,"Enter message");
    view_set_previous_callback(submenu_get_view(a->menu),back_home);
    View* radio_root=rt_marked_menu_init(&a->radio_mark,submenu_get_view(a->radio),RtMarkPineapple);
    view_set_previous_callback(radio_root,back_main);
    view_set_previous_callback(text_input_get_view(a->edit),back_main);
    view_set_previous_callback(widget_get_view(a->info),back_info);
    view_dispatcher_set_event_callback_context(a->vd,a);
    view_dispatcher_set_tick_event_callback(a->vd,radio_tick,50);
    view_dispatcher_add_view(a->vd,Home,a->home);
    view_dispatcher_add_view(a->vd,Main,submenu_get_view(a->menu));
    view_dispatcher_add_view(a->vd,Edit,text_input_get_view(a->edit));
    view_dispatcher_add_view(a->vd,Radio,radio_root);
    view_dispatcher_add_view(a->vd,Info,widget_get_view(a->info));
    view_dispatcher_attach_to_gui(a->vd,gui,ViewDispatcherTypeFullscreen);
    FURI_LOG_I("RadioTwo", "Startup: show home");
    RtStartupMode startup_mode=rt_startup_mode(a->startup);
    if(startup_mode==RtStartupDashboard){
        a->dashboard=true;
        view_dispatcher_switch_to_view(a->vd,Home);
    }else if(startup_mode==RtStartupSplash||!intro_begin(a)){
        view_dispatcher_switch_to_view(a->vd,Home);
    }
    FURI_LOG_I("RadioTwo", "Startup: dispatcher running");
    view_dispatcher_run(a->vd);
    if(a->intro){
        view_dispatcher_switch_to_view(a->vd,Home);
        rt_intro_free(a->intro);a->intro=NULL;
    }
    si4713_tx_stop(&a->fm_tx); radio_stop(a); audio_stop(a);
    rt_receiver_free(a->receiver);a->receiver=NULL;
    for(uint32_t i=0;i<LegacyViewCount;i++) view_dispatcher_remove_view(a->vd,i);
    view_free(a->fm_view);
    rt_marked_menu_free(&a->radio_mark);
    submenu_free(a->library); submenu_free(a->profiles); view_free(a->home); submenu_free(a->menu); submenu_free(a->radio); text_input_free(a->edit); widget_free(a->info);
    view_dispatcher_free(a->vd);
    furi_record_close(RECORD_GUI); furi_record_close(RECORD_DIALOGS); furi_record_close(RECORD_STORAGE);
    current_app=NULL;
    free(a); return 0;
}
