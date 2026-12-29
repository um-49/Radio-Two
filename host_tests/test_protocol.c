/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#include "rt_protocol.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint8_t frame[RT_FRAME_SIZE], rx[RT_FRAME_SIZE];
static size_t received, expected;
static unsigned accept(const uint8_t* p,size_t n) {
    unsigned complete=0;
    while(n--) if(rt_text_feed(rx,&received,&expected,*p++)) complete++;
    return complete;
}
static void reset(void) {rt_text_reset(&received,&expected);}
int main(void) {
    assert(rt_crc32((const uint8_t*)"123456789",9)==0xcbf43926u);
    char text[RT_TEXT_MAX+1];
    for(size_t n=0;n<RT_TEXT_MAX;n++) text[n]=(char)('A'+n%26);
    text[RT_TEXT_MAX]=0;
    /* Every legal message size, exact legacy format and validation. */
    for(size_t n=1;n<=RT_TEXT_MAX;n++) {
        size_t sz=rt_text_encode(frame,text,n);
        assert(sz==n+10 && !memcmp(frame,"RT04",4));
        assert(frame[4]==(uint8_t)n && frame[5]==(uint8_t)(n>>8));
        reset(); assert(accept(frame,sz)==1 && expected==sz);
        assert(!memcmp(rx+6,text,n));
    }
    puts("PASS 1000 valid lengths and unchanged RT04 frame layout");
    assert(!rt_text_encode(frame,text,0));
    assert(!rt_text_encode(frame,text,RT_TEXT_MAX+1));
    assert(!rt_text_encode(frame,"A\0B",3));
    const uint8_t malformed[][6]={{'R','T','0','4',0,0},{'R','T','0','4',0xe9,3},{'R','T','0','4',0xff,0xff}};
    size_t sz=rt_text_encode(frame,text,RT_TEXT_MAX);
    for(size_t i=0;i<sizeof(malformed)/sizeof(malformed[0]);i++){
        reset(); assert(!accept(malformed[i],6)); assert(!received && !expected);
        assert(accept(frame,sz)==1);
    }
    reset();
    uint8_t nulframe[11]={'R','T','0','4',1,0,0};
    uint32_t nulcrc=rt_crc32(nulframe+6,1);
    for(unsigned i=0;i<4;i++) nulframe[7+i]=(uint8_t)(nulcrc>>(8*i));
    assert(!accept(nulframe,sizeof(nulframe)) && !received && !expected);
    puts("PASS invalid lengths and embedded NUL rejected");
    /* Every possible truncated prefix should recover at the idle boundary. */
    for(size_t i=1;i<sz;i++) {
        reset(); assert(!accept(frame,i));
        rt_text_expire(&received,&expected,1999,0,2000);
        assert(received==i);
        rt_text_expire(&received,&expected,2000,0,2000);
        assert(!received && !expected);
        assert(accept(frame,sz)==1);
    }
    puts("PASS every one of 1009 truncated-frame positions recovers after idle");
    reset(); assert(!accept(frame,32)); rt_text_expire(&received,&expected,1000,UINT32_MAX-999u,2000); assert(!received && !expected);
    assert(accept(frame,sz)==1);
    reset(); frame[50]^=0x80; assert(!accept(frame,sz)); assert(!received && !expected);
    frame[50]^=0x80; assert(accept(frame,sz)==1);
    reset(); assert(!accept((const uint8_t*)"noiseRRT",8));
    assert(accept(frame,sz)==1);
    assert(accept(frame,sz)==1); /* Completed state cannot overflow next frame. */
    puts("PASS rollover, corrupt CRC, framing noise and consecutive frames");
    /* Feed reproducible pseudo-random input with canary padding around frame. */
    struct { uint8_t pre; uint8_t data[RT_FRAME_SIZE]; uint8_t post; } guard={0xa5,{0},0x5a};
    reset(); uint32_t rng=0x12345678u;
    for(unsigned i=0;i<200000;i++){
        rng=rng*1664525u+1013904223u;
        (void)rt_text_feed(guard.data,&received,&expected,(uint8_t)(rng>>24));
        assert(received<=RT_FRAME_SIZE && expected<=RT_FRAME_SIZE);
        if(i%97==0) rt_text_expire(&received,&expected,i,0,2000);
        assert(guard.pre==0xa5 && guard.post==0x5a);
    }
    puts("PASS 200000 pseudo-random bytes, parser bounds and canaries");
    return 0;
}
