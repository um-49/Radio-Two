/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#include "rt_media.h"
#include <string.h>
static uint16_t le16(const uint8_t* p){return (uint16_t)p[0]|((uint16_t)p[1]<<8);}
static uint32_t le32(const uint8_t* p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
RtMediaKind rt_media_detect(const uint8_t* h,size_t n){
    if(n>=12&&!memcmp(h,"RIFF",4)&&!memcmp(h+8,"WAVE",4))return RtMediaWav;
    if(n>=8&&!memcmp(h,"fLaC",4)&&(h[4]&127u)==0&&h[5]==0&&h[6]==0&&h[7]==34)return RtMediaFlac;
    if(n>=10&&!memcmp(h,"ID3",3)&&h[3]>=2&&h[3]<=4&&!(h[6]&128u)&&!(h[7]&128u)&&!(h[8]&128u)&&!(h[9]&128u))return RtMediaMp3;
    if(n>=4&&h[0]==255&&(h[1]&0xe0)==0xe0&&(h[1]&0x18)!=0x08&&(h[1]&6)==2&&
       (h[2]&0xf0)!=0xf0&&(h[2]&0x0c)!=0x0c)return RtMediaMp3;
    return RtMediaUnknown;
}
bool rt_media_allowed(RtMediaKind kind,uint64_t size,bool transfer){
    uint32_t limit=transfer?RT_TRANSFER_MAX_BYTES:RT_PLAYBACK_MAX_BYTES;
    if(size>limit)return false;
    switch(kind){
    case RtMediaWav:return size>=44;
    case RtMediaFlac:return size>=42;
    case RtMediaMp3:return !transfer&&size>=4;
    default:return false;
    }
}
const char* rt_media_name(RtMediaKind kind){
    switch(kind){case RtMediaWav:return "WAV";case RtMediaFlac:return "FLAC";case RtMediaMp3:return "MP3";default:return "Audio";}
}
RtMediaKind rt_file_kind(uint8_t wire_kind){return wire_kind==0?RtMediaWav:wire_kind==1?RtMediaFlac:RtMediaUnknown;}
bool rt_retry_due(uint32_t now,uint32_t last,uint32_t interval){return now-last>=interval;}
bool rt_wave_parse(RtReadAt read,void* ctx,uint64_t total,RtWave* wave){
    uint8_t h[12],c[8],fmt[16];
    RtWave w={0};bool format=false,data=false;
    if(!rt_media_allowed(RtMediaWav,total,false)||!read(ctx,0,h,sizeof(h))||rt_media_detect(h,sizeof(h))!=RtMediaWav)return false;
    uint64_t declared=(uint64_t)le32(h+4)+8;
    if(declared<12||declared>total)return false;
    /* Bound metadata-chunk traversal, independent of overall file size. */
    for(uint64_t pos=12, chunks=0;pos+8<=declared&&chunks<4096;chunks++){
        if(!read(ctx,(uint32_t)pos,c,sizeof(c)))return false;
        uint32_t n=le32(c+4);pos+=8;
        if(n>declared-pos||pos+n+(n&1u)>declared)return false;
        if(!memcmp(c,"fmt ",4)&&!format&&n>=16&&read(ctx,(uint32_t)pos,fmt,sizeof(fmt))){
            w.channels=le16(fmt+2);w.rate=le32(fmt+4);w.bits=le16(fmt+14);
            format=le16(fmt)==1&&(w.channels==1||w.channels==2)&&
                 (w.bits==8||w.bits==16||w.bits==24||w.bits==32)&&w.rate>=8000&&w.rate<=48000&&
                 le16(fmt+12)==w.channels*(w.bits/8)&&le32(fmt+8)==w.rate*w.channels*(w.bits/8);
        }else if(!memcmp(c,"data",4)&&!data){
            data=true;w.bytes=n;w.offset=(uint32_t)pos;
        }
        if(format&&data){
            if(!w.bytes||w.bytes%(w.channels*(w.bits/8)))return false;
            *wave=w;return true;
        }
        pos+=(uint64_t)n+(n&1u);
    }
    return false;
}
