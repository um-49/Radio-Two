/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#include "rt_dual_bus.h"
#include "furi_hal_resources.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
const GpioPin gpio_ext_pc0={0},gpio_ext_pc1={1},gpio_ext_pc3={3},gpio_ext_pa4={4},gpio_ext_pa6={6},gpio_ext_pb2={2};
const FuriHalSpiBusHandle furi_hal_spi_bus_handle_external={&gpio_ext_pa4};
static bool cc_init,nrf_init,selected,ce_out,ce_high,cc_ready,cc_present,cc_hiz,nrf_present;
static uint8_t selected_pin,cfg,en_aa;
static unsigned cc_writes,nrf_writes;
void furi_delay_ms(uint32_t n){assert(n<=1);}
uint32_t furi_ms_to_ticks(uint32_t n){return n;}
void furi_hal_gpio_write(const GpioPin* p,bool value){
    assert(p->id==2);if(value)assert(ce_out&&cc_hiz&&nrf_init&&cc_init);
    ce_high=value;
}
void furi_hal_gpio_init(const GpioPin* p,GpioMode m,GpioPull pull,GpioSpeed speed){
    assert(p->id==2&&speed==GpioSpeedLow);
    if(m==GpioModeOutputPushPull){assert(cc_hiz&&cc_init&&nrf_init&&pull==GpioPullNo);ce_out=true;}
    else {assert(m==GpioModeInput||m==GpioModeAnalog);ce_out=false;ce_high=false;}
}
bool furi_hal_gpio_read(const GpioPin* p){assert(p->id==6&&selected&&selected_pin==4);return !cc_ready;}
void furi_hal_spi_bus_handle_init(const FuriHalSpiBusHandle* h){
    assert(!selected);
    if(h->cs->id==3){assert(!nrf_init);nrf_init=true;}
    else{assert(h->cs->id==4&&!cc_init);cc_init=true;}
}
void furi_hal_spi_bus_handle_deinit(const FuriHalSpiBusHandle* h){
    assert(!selected);
    if(h->cs->id==3){assert(nrf_init);nrf_init=false;}
    else{assert(h->cs->id==4&&cc_init);cc_init=false;}
}
void furi_hal_spi_acquire(const FuriHalSpiBusHandle* h){
    assert(!selected);selected=true;selected_pin=h->cs->id;
    assert((selected_pin==3&&nrf_init)||(selected_pin==4&&cc_init&&nrf_init));
}
void furi_hal_spi_release(const FuriHalSpiBusHandle* h){assert(selected&&selected_pin==h->cs->id);selected=false;}
bool furi_hal_spi_bus_trx(const FuriHalSpiBusHandle* h,const uint8_t* tx,uint8_t* rx,size_t n,uint32_t ms){
    assert(selected&&selected_pin==h->cs->id&&ms==20);memset(rx,0,n);
    if(selected_pin==4){
        if(!cc_present){memset(rx,0xff,n);return true;}
        switch(tx[0]){
        case 0xf0:assert(n==2);rx[1]=0;break;
        case 0xf1:assert(n==2);rx[1]=0x14;break;
        case 0x36:assert(n==1);cc_writes++;break;
        case 0xf5:assert(n==2);rx[1]=1;break;
        case 0x02:assert(n==2&&tx[1]==0x2e&&!ce_out);cc_hiz=true;cc_writes++;break;
        case 0x82:assert(n==2);rx[1]=cc_hiz?0x2e:0;break;
        default:assert(!"CC1101 TX or unsupported command");
        }
    }else{
        if(!nrf_present){memset(rx,0xff,n);return true;}
        rx[0]=0x0e;
        switch(tx[0]){
        case 0:assert(n==2);rx[1]=cfg;break;
        case 0x20:assert(n==2&&tx[1]==0x0c);cfg=tx[1];nrf_writes++;break;
        case 1:assert(n==2);rx[1]=en_aa;break;
        case 0x21:assert(n==2&&tx[1]==0);en_aa=0;nrf_writes++;break;
        case 0xe1:assert(n==1);break;
        default:assert(!"unexpected nRF24 command");
        }
    }
    return true;
}
static void setup(void){
    cc_init=nrf_init=selected=ce_out=ce_high=cc_hiz=false;
    cc_ready=cc_present=nrf_present=true;cfg=8;en_aa=0x3f;cc_writes=nrf_writes=0;
}
int main(void){
    RtDualBus b={0};RtNrfIo io={0};
    setup();assert(rt_dual_nrf_open(&b,&io));assert(cc_init&&nrf_init&&ce_out&&!ce_high&&cc_hiz&&cc_writes==2);
    io.ce(io.context,true);io.ce(io.context,false);rt_dual_close(&b);assert(!cc_init&&!nrf_init&&!ce_out&&!selected);
    setup();cc_present=false;assert(!rt_dual_nrf_open(&b,&io));assert(!ce_out&&!cc_init&&!nrf_init);
    setup();cc_ready=false;assert(!rt_dual_nrf_open(&b,&io));assert(!ce_out&&!cc_init&&!nrf_init);
    puts("PASS dual SPI CS isolation, verified CC1101 idle/high-impedance, no CE drive on failed detection");
    setup();assert(rt_dual_cc_hold(&b));assert(!ce_out&&!cc_init&&nrf_init&&cfg==0x0c&&en_aa==0);
    rt_dual_close(&b);assert(!nrf_init&&!cc_init&&!selected);
    setup();nrf_present=false;assert(!rt_dual_cc_hold(&b));assert(!ce_out&&!nrf_init&&!cc_init);
    puts("PASS dual CC1101 handoff verifies NRF24 power-down and holds CSN until release; absent NRF24 fails safely");
}
