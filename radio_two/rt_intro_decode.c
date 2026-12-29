/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#include "rt_intro_assets.h"
#include <string.h>
bool rt_intro_unpack(const uint8_t* src,size_t size,uint8_t* dst){
    if(!src||!dst||size>RT_INTRO_PACKED_MAX)return false;
    size_t in=0,out=0;
    while(in<size){
        uint8_t b=src[in++];
        if(b==128)return false;
        size_t n=b<128?b+1u:257u-b;
        if(n>RT_INTRO_BITMAP_SIZE-out)return false;
        if(b<128){
            if(n>size-in)return false;
            memcpy(dst+out,src+in,n);in+=n;
        }else{
            if(in==size)return false;
            memset(dst+out,src[in++],n);
        }
        out+=n;
    }
    return out==RT_INTRO_BITMAP_SIZE;
}
uint16_t rt_intro_frame_at(uint32_t ms){
    uint16_t lo=0,hi=rt_intro_frame_count;
    while(hi-lo>1){uint16_t mid=lo+(hi-lo)/2;if(rt_intro_frames[mid].ms<=ms)lo=mid;else hi=mid;}
    return lo;
}
uint16_t rt_intro_note_at(uint32_t ms){
    uint16_t lo=0,hi=rt_intro_note_count;
    while(hi-lo>1){uint16_t mid=lo+(hi-lo)/2;if(rt_intro_notes[mid].ms<=ms)lo=mid;else hi=mid;}
    return lo;
}
float rt_intro_volume(uint8_t velocity,uint32_t ms){
    if(ms>=RT_INTRO_END_MS)return 0.f;
    /* Nominal -3 dB amplitude multiplier relative to 1.9; actual SPL is hardware dependent. */
    float volume=(0.60f*0.7079458f)*(float)velocity/127.f;
    if(ms>RT_INTRO_FADE_MS)volume*= (float)(RT_INTRO_END_MS-ms)/(float)(RT_INTRO_END_MS-RT_INTRO_FADE_MS);
    return volume;
}
