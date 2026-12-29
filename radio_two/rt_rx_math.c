/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#include "rt_rx_math.h"
#include "rt_protocol.h"
#include <string.h>
const RtRxBand rt_rx_bands[RT_SUB_BANDS]={{300000000u,348000000u},{387000000u,464000000u},{779000000u,928000000u}};
int rt_rx_band(uint32_t hz) {
    for(unsigned i=0;i<RT_SUB_BANDS;i++)if(hz>=rt_rx_bands[i].lo&&hz<=rt_rx_bands[i].hi)return (int)i;
    return -1;
}
uint32_t rt_rx_bin_hz(unsigned band,unsigned bin) {
    if(band>=RT_SUB_BANDS||bin>=RT_SUB_BINS)return 0;
    const RtRxBand* b=&rt_rx_bands[band];
    return b->lo+(uint32_t)(((uint64_t)(b->hi-b->lo)*bin)/(RT_SUB_BINS-1));
}
uint32_t rt_rx_sub_step(uint32_t hz,int direction) {
    int band=rt_rx_band(hz);
    if(band<0)return 433920000u;
    const RtRxBand* b=&rt_rx_bands[band];
    if(direction>0)return b->hi-hz<100000u?b->hi:hz+100000u;
    if(direction<0)return hz-b->lo<100000u?b->lo:hz-100000u;
    return hz;
}
/* Anchor to 6.25 kHz grid, preserving direction from off-grid starts. */
uint32_t rt_rx_sub_fine_step(uint32_t hz,int direction){
    int band=rt_rx_band(hz);
    if(band<0)return 433920000u;
    if(!direction)return hz;
    const RtRxBand* b=&rt_rx_bands[band];
    uint32_t off=hz-b->lo;
    if(direction>0){
        uint32_t next=b->lo+(off/6250u+1u)*6250u;
        return next>b->hi?b->hi:next;
    }
    if(!off)return b->lo;
    return b->lo+((off-1u)/6250u)*6250u;
}
bool rt_rx_fm_valid(uint16_t f){return f>=8810&&f<=10790&&(f-8810)%20==0;}
uint16_t rt_rx_fm_bin(unsigned bin){return bin<RT_FM_BINS?(uint16_t)(8810u+20u*bin):0;}
uint16_t rt_rx_fm_step(uint16_t f,int d){
    if(!rt_rx_fm_valid(f))return 8810;
    if(d>0)return f<10790?f+20:8810;
    if(d<0)return f>8810?f-20:10790;
    return f;
}
uint8_t rt_rx_rssi_scale(int d){return d<=-110?0:d>=-30?80:(uint8_t)(d+110);}
uint8_t rt_rx_rnl_scale(uint8_t v){return v==255?0:v>80?80:v;}
bool rt_rx_notify_new(bool have,uint32_t prev,uint32_t cur,uint32_t now,uint32_t at,uint32_t interval){
    return !have||prev!=cur||(uint32_t)(now-at)>=interval;
}
void rt_rx_presets_default(RtRxPresets* p){
    *p=(RtRxPresets){{315000000u,433920000u,915000000u},{8810,9990,10790}};
}
static void put(uint8_t* p,uint32_t v,unsigned n){while(n--){*p++=(uint8_t)v;v>>=8;}}
static uint32_t get(const uint8_t* p,unsigned n){uint32_t v=0;for(unsigned i=0;i<n;i++)v|=(uint32_t)p[i]<<(8*i);return v;}
void rt_rx_presets_encode(const RtRxPresets* p,uint8_t out[RT_RX_PRESET_BYTES]){
    memcpy(out,"RXP1",4);
    for(unsigned i=0;i<RT_RX_SLOTS;i++){put(out+4+4*i,p->sub[i],4);put(out+16+2*i,p->fm[i],2);}
    put(out+22,rt_crc32(out,22),4);
}
bool rt_rx_presets_decode(RtRxPresets* p,const uint8_t* b,size_t n){
    if(n!=RT_RX_PRESET_BYTES||memcmp(b,"RXP1",4)||get(b+22,4)!=rt_crc32(b,22))return false;
    RtRxPresets x;
    for(unsigned i=0;i<RT_RX_SLOTS;i++){
        x.sub[i]=get(b+4+4*i,4);x.fm[i]=(uint16_t)get(b+16+2*i,2);
        if(rt_rx_band(x.sub[i])<0||!rt_rx_fm_valid(x.fm[i]))return false;
    }
    *p=x;return true;
}
