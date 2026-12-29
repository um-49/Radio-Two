/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#include "rt_media.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include <stdint.h>
/* Virtual file: no allocation proportional to the advertised size. */
typedef struct {uint8_t h[44];uint64_t total;unsigned reads;} Fake;
static void put16(uint8_t* p,uint16_t n){p[0]=n;p[1]=n>>8;}
static void put32(uint8_t* p,uint32_t n){for(unsigned i=0;i<4;i++)p[i]=n>>(8*i);}
static bool read_at(void* ctx,uint32_t offset,uint8_t* out,size_t n){
    Fake* f=ctx;f->reads++;
    if((uint64_t)offset+n>f->total)return false;
    for(size_t i=0;i<n;i++)out[i]=(uint64_t)offset+i<sizeof(f->h)?f->h[offset+i]:0;
    return true;
}
static void wave(Fake* f,uint32_t size){
    memset(f,0,sizeof(*f));f->total=size;
    memcpy(f->h,"RIFF",4);put32(f->h+4,size-8);memcpy(f->h+8,"WAVEfmt ",8);
    put32(f->h+16,16);put16(f->h+20,1);put16(f->h+22,1);
    put32(f->h+24,8000);put32(f->h+28,8000);put16(f->h+32,1);put16(f->h+34,8);
    memcpy(f->h+36,"data",4);put32(f->h+40,size-44);
}
int main(void){
    uint8_t wav[12]={'R','I','F','F',0,0,0,0,'W','A','V','E'};
    uint8_t flac[12]={'f','L','a','C',0,0,0,34};
    uint8_t mp3[12]={0xff,0xfb,0x90,0x64};
    uint8_t id3[12]={'I','D','3',4,0,0,0,0,0,0};
    assert(rt_media_detect(wav,sizeof(wav))==RtMediaWav);
    assert(rt_media_detect(flac,sizeof(flac))==RtMediaFlac);
    assert(rt_media_detect(mp3,sizeof(mp3))==RtMediaMp3);
    assert(rt_media_detect(id3,sizeof(id3))==RtMediaMp3);
    assert(rt_media_detect(wav,11)==RtMediaUnknown);
    flac[7]=33;assert(rt_media_detect(flac,12)==RtMediaUnknown);
    id3[6]=128;assert(rt_media_detect(id3,12)==RtMediaUnknown);
    for(unsigned k=RtMediaWav;k<=RtMediaMp3;k++){
        RtMediaKind kind=(RtMediaKind)k;
        assert(rt_media_allowed(kind,RT_PLAYBACK_MAX_BYTES-1,false));
        assert(rt_media_allowed(kind,RT_PLAYBACK_MAX_BYTES,false));
        assert(!rt_media_allowed(kind,RT_PLAYBACK_MAX_BYTES+1,false));
        assert(!rt_media_allowed(kind,UINT64_MAX,false));
        assert(rt_media_allowed(kind,RT_TRANSFER_MAX_BYTES-1,true)==(kind!=RtMediaMp3));
        assert(rt_media_allowed(kind,RT_TRANSFER_MAX_BYTES,true)==(kind!=RtMediaMp3));
        assert(!rt_media_allowed(kind,RT_TRANSFER_MAX_BYTES+1,true));
    }
    assert(rt_file_kind(0)==RtMediaWav&&rt_file_kind(1)==RtMediaFlac&&rt_file_kind(2)==RtMediaUnknown);
    assert(!rt_media_allowed(RtMediaUnknown,1,true));
    assert(!rt_media_allowed(RtMediaWav,43,true)&&!rt_media_allowed(RtMediaFlac,41,true));
    Fake f;RtWave w;
    wave(&f,RT_PLAYBACK_MAX_BYTES);
    assert(rt_wave_parse(read_at,&f,f.total,&w)&&w.bytes==RT_PLAYBACK_MAX_BYTES-44&&w.offset==44&&w.rate==8000&&w.channels==1&&w.bits==8&&f.reads<=4);
    wave(&f,RT_PLAYBACK_MAX_BYTES+2);assert(!rt_wave_parse(read_at,&f,f.total,&w));
    wave(&f,64);put32(f.h+40,100);assert(!rt_wave_parse(read_at,&f,f.total,&w));
    wave(&f,64);put16(f.h+20,3);assert(!rt_wave_parse(read_at,&f,f.total,&w));
    wave(&f,64);put16(f.h+34,16);assert(!rt_wave_parse(read_at,&f,f.total,&w));
    wave(&f,64);put32(f.h+4,0xffffffffu);assert(!rt_wave_parse(read_at,&f,f.total,&w));
    /* Millions of paced retries across repeated 32-bit rollover; no counter or session deadline. */
    uint32_t last=0xffffff00u;
    for(unsigned i=0;i<2000000;i++){
        uint32_t wait=i&1?3000u:1500u;
        assert(!rt_retry_due(last+wait-1,last,wait)&&rt_retry_due(last+wait,last,wait));
        last+=wait;
    }
    puts("PASS media signatures, both exact decimal caps, transfer format mapping, 108 MB streaming WAV metadata, malformed bounds and prolonged retry pacing");
}
