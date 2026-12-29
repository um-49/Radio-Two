/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#include "rt_nrf24_rx.h"
#include "rt_protocol.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct {
    uint8_t regs[32][5],frames[3][32];
    unsigned calls,fail_at,ce_highs,queue,head;
    int bad_reg;
    bool ce,absent;
} Device;
static bool transfer(void* ctx,const uint8_t* tx,uint8_t* rx,size_t len){
    Device* d=ctx;assert(len>0&&len<=33);
    ++d->calls;if(d->calls==d->fail_at)return false;
    memset(rx,0,len);
    if(d->absent){memset(rx,0xff,len);return true;}
    rx[0]=0x0e;
    uint8_t c=tx[0];
    if(c<=0x1f){
        assert(len<=6);
        if(c==23)rx[1]=d->queue?0:1;
        else memcpy(rx+1,d->regs[c],len-1);
        if(c==d->bad_reg)rx[1]^=0x80;
    }else if(c>=0x20&&c<=0x3f){
        uint8_t reg=c&31;
        assert(len<=6);
        if(reg==0)assert(tx[1]==0x0c||tx[1]==0x0f); /* never PTX */
        if(reg==1)assert(tx[1]==0); /* no auto-ACK */
        if(reg==5)assert(!d->ce&&tx[1]<RT_NRF_CHANNELS);
        if(reg!=7)memcpy(d->regs[reg],tx+1,len-1);
    }else if(c==0xe1){assert(len==1);}
    else if(c==0xe2){assert(len==1);d->queue=d->head=0;}
    else if(c==0x61){
        assert(len==33&&d->queue);memcpy(rx+1,d->frames[d->head++],32);--d->queue;
    }else assert(!"Unexpected command including TX payload/ACK payload");
    return true;
}
static void ce(void* ctx,bool high){
    Device* d=ctx;d->ce=high;
    if(high){assert(d->regs[0][0]==0x0f&&d->regs[1][0]==0&&d->regs[4][0]==0&&d->regs[5][0]<RT_NRF_CHANNELS);++d->ce_highs;}
}
static void setup(Device* d){memset(d,0,sizeof(*d));d->regs[0][0]=8;d->regs[1][0]=0x3f;d->bad_reg=-1;}
static void frame(uint8_t* f,const char* s){
    memset(f,0,32);memcpy(f,"RT25",4);size_t n=strlen(s);assert(n<=23);f[4]=(uint8_t)n;memcpy(f+5,s,n);
    uint32_t crc=rt_crc32(f,28);for(unsigned i=0;i<4;i++)f[28+i]=(uint8_t)(crc>>(8*i));
}
int main(void){
    Device d;setup(&d);RtNrfRx r={0};RtNrfIo io={&d,transfer,ce};
    assert(rt_nrf24_begin(&r,&io,NrfEnergy,40,100)&&!d.ce&&r.state==NrfWaiting);
    unsigned startup=d.calls;rt_nrf24_tick(&r,104,5);assert(!d.ce);rt_nrf24_tick(&r,105,5);assert(d.ce&&r.state==NrfActive);
    for(uint8_t i=0;i<RT_NRF_CHANNELS;i++){
        bool hit;assert(rt_nrf24_tune(&r,i));d.regs[9][0]=i&1;
        assert(rt_nrf24_sample(&r,&hit)&&hit==(bool)(i&1));
    }
    assert(!rt_nrf24_tune(&r,84));rt_nrf24_stop(&r);assert(!d.ce&&d.regs[0][0]==0x0c&&d.regs[1][0]==0);
    puts("PASS nRF24 84 receive-only channels, RPD, CE sequencing, power-down and no ACK/TX payload");
    for(unsigned i=1;i<=startup;i++){
        setup(&d);d.fail_at=i;assert(!rt_nrf24_begin(&r,&io,NrfEnergy,40,0));assert(!d.ce&&d.ce_highs==0&&r.state==NrfFault);rt_nrf24_stop(&r);
    }
    setup(&d);d.absent=true;assert(!rt_nrf24_begin(&r,&io,NrfEnergy,40,0));assert(!d.ce);rt_nrf24_stop(&r);
    setup(&d);assert(rt_nrf24_begin(&r,&io,NrfEnergy,40,UINT32_MAX-2));rt_nrf24_tick(&r,2,5);assert(d.ce);d.regs[9][0]=0xff;bool hit;assert(!rt_nrf24_sample(&r,&hit)&&!d.ce&&r.state==NrfFault);rt_nrf24_stop(&r);
    setup(&d);assert(rt_nrf24_begin(&r,&io,NrfEnergy,40,0));rt_nrf24_tick(&r,5,5);d.regs[1][0]=1;assert(!rt_nrf24_sample(&r,&hit)&&!d.ce&&r.state==NrfFault);rt_nrf24_stop(&r);
    puts("PASS nRF24 every startup SPI fault, no device, invalid RPD/ACK readback and rollover");
    setup(&d);assert(rt_nrf24_begin(&r,&io,NrfPacket,40,0));rt_nrf24_tick(&r,5,5);
    assert(!memcmp(d.regs[10],"RT245",5)&&d.regs[2][0]==1&&d.regs[17][0]==32);
    frame(d.frames[0],"Hello test");frame(d.frames[1],"Corrupt");d.frames[1][10]^=1;frame(d.frames[2],"Second message");d.queue=3;
    char text[24]={0};uint8_t got;
    assert(rt_nrf24_poll(&r,text,&got)&&got==2&&!strcmp(text,"Second message"));
    assert(rt_nrf24_poll(&r,text,&got)&&got==0);
    rt_nrf24_stop(&r);
    uint8_t f[32];frame(f,"12345678901234567890123");assert(rt_nrf24_decode(f,text)&&strlen(text)==23);
    for(unsigned i=0;i<32;i++){f[i]^=1;assert(!rt_nrf24_decode(f,text));f[i]^=1;}
    frame(f,"bad\n");assert(!rt_nrf24_decode(f,text));
    frame(f,"");assert(!rt_nrf24_decode(f,text));
    puts("PASS addressed RT25 text framing, 23-byte limit, CRC, malformed input, bounded FIFO and no auto-ACK");
}
