/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#include "rt_rx_math.h"
#include "rt_protocol.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
    for(unsigned i=0;i<RT_SUB_BANDS;i++){
        uint32_t lo=rt_rx_bands[i].lo,hi=rt_rx_bands[i].hi;
        assert(rt_rx_sub_fine_step(lo,-1)==lo&&rt_rx_sub_fine_step(hi,1)==hi);
        assert(rt_rx_sub_fine_step(lo+1,1)==lo+6250&&rt_rx_sub_fine_step(lo+1,-1)==lo);
        for(uint32_t f=lo;f<hi;f+=6250){
            assert(rt_rx_sub_fine_step(f,1)==f+6250);
            assert(rt_rx_sub_fine_step(f+6250,-1)==f);
        }
    }
    puts("PASS all 6.25-kHz fine-tuning steps and band boundaries");

    for(unsigned b=0;b<RT_SUB_BANDS;b++){
        uint32_t prev=0;
        for(unsigned i=0;i<RT_SUB_BINS;i++){
            uint32_t f=rt_rx_bin_hz(b,i);
            assert(rt_rx_band(f)==(int)b && f>prev);
            prev=f;
        }
        assert(rt_rx_bin_hz(b,0)==rt_rx_bands[b].lo);
        assert(prev==rt_rx_bands[b].hi);
        assert(rt_rx_sub_step(prev,1)==prev);
        assert(rt_rx_sub_step(rt_rx_bands[b].lo,-1)==rt_rx_bands[b].lo);
    }
    assert(!rt_rx_bin_hz(3,0)&&!rt_rx_bin_hz(1,64));
    assert(rt_rx_band(100000000u)==-1&&rt_rx_band(350000000u)==-1&&rt_rx_band(700000000u)==-1);
    assert(rt_rx_sub_step(433920000u,1)==434020000u);
    for(unsigned i=0;i<RT_FM_BINS;i++)assert(rt_rx_fm_valid(rt_rx_fm_bin(i)));
    assert(rt_rx_fm_bin(0)==8810&&rt_rx_fm_bin(99)==10790&&!rt_rx_fm_bin(100));
    assert(rt_rx_fm_step(8810,-1)==10790&&rt_rx_fm_step(10790,1)==8810);
    assert(rt_rx_rssi_scale(-150)==0&&rt_rx_rssi_scale(-110)==0&&rt_rx_rssi_scale(-70)==40&&rt_rx_rssi_scale(-20)==80);
    assert(rt_rx_rnl_scale(255)==0&&rt_rx_rnl_scale(90)==80&&rt_rx_rnl_scale(10)==10);
    puts("PASS all Sub-GHz scan bins, FM channel grid, bounds, tuning and meter scaling");
    RtRxPresets a,b;rt_rx_presets_default(&a);uint8_t data[RT_RX_PRESET_BYTES];
    a.sub[0]=433920000u;a.fm[2]=10110;rt_rx_presets_encode(&a,data);
    assert(rt_rx_presets_decode(&b,data,sizeof(data)));
    for(unsigned i=0;i<RT_RX_SLOTS;i++){assert(a.sub[i]==b.sub[i]&&a.fm[i]==b.fm[i]);}
    assert(!rt_rx_presets_decode(&b,data,sizeof(data)-1));
    for(unsigned i=0;i<sizeof(data);i++){data[i]^=1;assert(!rt_rx_presets_decode(&b,data,sizeof(data)));data[i]^=1;}
    a.sub[0]=100000000u;rt_rx_presets_encode(&a,data);assert(!rt_rx_presets_decode(&b,data,sizeof(data)));
    rt_rx_presets_default(&a);a.fm[0]=8811;rt_rx_presets_encode(&a,data);assert(!rt_rx_presets_decode(&b,data,sizeof(data)));
    puts("PASS six preset values, round trip, CRC corruption, invalid frequencies");
    assert(rt_rx_notify_new(false,1,1,0,0,10000));
    assert(!rt_rx_notify_new(true,1,1,9999,0,10000));
    assert(rt_rx_notify_new(true,1,1,10000,0,10000));
    assert(rt_rx_notify_new(true,1,2,1,0,10000));
    assert(!rt_rx_notify_new(true,1,1,100,UINT32_MAX-100,10000));
    assert(rt_rx_notify_new(true,1,1,10000,UINT32_MAX-100,10000));
    puts("PASS incoming-message notification deduplication and tick rollover");
}
