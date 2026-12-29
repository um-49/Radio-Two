/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#include "rt_protocol.h"
#include <string.h>

uint32_t rt_crc32(const uint8_t* p, size_t n) {
    uint32_t c=0xffffffffu;
    static const uint32_t table[16]={
        0x00000000u,0x1db71064u,0x3b6e20c8u,0x26d930acu,
        0x76dc4190u,0x6b6b51f4u,0x4dbdf21cu,0x5005713cu,
        0xedb88320u,0xf00f9344u,0xd6d6a3e8u,0xcb61b38cu,
        0x9b64c2b0u,0x86d3d2d4u,0xa00ae278u,0xbdbdf21cu};
    while(n--) { c^=*p++; c=(c>>4)^table[c&15u]; c=(c>>4)^table[c&15u]; }
    return ~c;
}
void rt_text_reset(size_t* received, size_t* expected) {
    *received=0; *expected=0;
}
void rt_text_expire(size_t* received, size_t* expected, uint32_t now, uint32_t last_rx, uint32_t gap) {
    if(*received && (uint32_t)(now-last_rx)>=gap) rt_text_reset(received,expected);
}
size_t rt_text_encode(uint8_t frame[RT_FRAME_SIZE], const char* text, size_t n) {
    if(!n || n>RT_TEXT_MAX || memchr(text,0,n)) return 0;
    memcpy(frame,"RT04",4); frame[4]=(uint8_t)n; frame[5]=(uint8_t)(n>>8);
    memcpy(frame+6,text,n);
    uint32_t crc=rt_crc32(frame+6,n);
    for(unsigned i=0;i<4;i++) frame[6+n+i]=(uint8_t)(crc>>(8*i));
    return n+10;
}
bool rt_text_feed(uint8_t frame[RT_FRAME_SIZE], size_t* received, size_t* expected, uint8_t b) {
    /* A completed/invalid state must never write past the allocated frame. */
    if(*received>=RT_FRAME_SIZE || (*expected && *received>=*expected))
        rt_text_reset(received,expected);
    if(*received<4 && b!=(uint8_t)"RT04"[*received]) {
        rt_text_reset(received,expected);
        if(b=='R') {frame[0]=b; *received=1;}
        return false;
    }
    frame[(*received)++]=b;
    if(*received==6) {
        *expected=10u+(size_t)frame[4]+((size_t)frame[5]<<8);
        if(*expected<=10 || *expected>RT_FRAME_SIZE) {
            rt_text_reset(received,expected); return false;
        }
    }
    if(*expected && *received==*expected) {
        size_t n=*expected-10;
        uint32_t crc=0;
        for(unsigned i=0;i<4;i++) crc|=(uint32_t)frame[6+n+i]<<(8*i);
        if(!memchr(frame+6,0,n) && rt_crc32(frame+6,n)==crc) return true;
        rt_text_reset(received,expected);
    }
    return false;
}
