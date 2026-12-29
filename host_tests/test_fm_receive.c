/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "furi_hal.h"
#include "furi_hal_i2c_config.h"
#include "furi_hal_resources.h"
#include "si4713_rx.h"
#include "rt_rx_math.h"
const FuriHalI2cBusHandle furi_hal_i2c_handle_external={1};
const GpioPin gpio_ext_pc0={0},gpio_ext_pc1={1},gpio_ext_pc3={3};
static enum { Ok,Absent,WrongPart,BusLow,StuckStc,BadFrequency,BadPower,BadLevel,FailWrite,FailRead } scenario;
static bool locked,reset,analog,identified,booted,power_off,measured,stc_wait;
static uint8_t addr,cmd,identify_arg;
static uint16_t frequency;
static unsigned writes,reads,measurements,fail_at;
static uint32_t now;
uint32_t furi_ms_to_ticks(uint32_t n){return n;}
void furi_delay_ms(uint32_t n){assert(n<=10);}
void furi_hal_gpio_write(const GpioPin* p,bool value){
    assert(p->id==3);
    if(value)assert(locked&&!analog);
    reset=value;
    if(!value){identified=booted=power_off=measured=stc_wait=false;}
}
void furi_hal_gpio_init(const GpioPin* p,GpioMode m,GpioPull pull,GpioSpeed speed){
    assert(p->id==3&&pull==GpioPullNo&&speed==GpioSpeedLow);
    analog=m==GpioModeAnalog;if(analog)assert(!reset);
}
bool furi_hal_gpio_read(const GpioPin* p){assert(locked&&p->id<2);return scenario!=BusLow;}
void furi_hal_i2c_acquire(const FuriHalI2cBusHandle* h){assert(h==&furi_hal_i2c_handle_external&&!locked);locked=true;}
void furi_hal_i2c_release(const FuriHalI2cBusHandle* h){assert(h==&furi_hal_i2c_handle_external&&locked);locked=false;}
bool furi_hal_i2c_is_device_ready(const FuriHalI2cBusHandle* h,uint8_t a,uint32_t t){
    assert(locked&&reset&&h==&furi_hal_i2c_handle_external&&t==20);return scenario!=Absent&&a==addr;
}
bool furi_hal_i2c_tx(const FuriHalI2cBusHandle* h,uint8_t a,const uint8_t* d,size_t n,uint32_t t){
    assert(locked&&reset&&h==&furi_hal_i2c_handle_external&&a==addr&&t==20);
    ++writes;if(scenario==FailWrite&&writes==fail_at)return false;
    cmd=d[0];
    switch(cmd){
    case 1:assert(n==3&&d[2]==0x50);identify_arg=d[1];
        if(d[1]==0x0f)assert(!identified&&!booted);else{assert(d[1]==0x12&&identified);booted=true;}break;
    case 0x31:assert(booted&&n==5&&!d[1]&&!d[2]&&!d[3]&&!d[4]);power_off=true;stc_wait=true;break;
    case 0x32:assert(booted&&power_off&&n==5&&!d[1]&&!d[4]);
        frequency=((uint16_t)d[2]<<8)|d[3];assert(rt_rx_fm_valid(frequency));measured=true;stc_wait=true;++measurements;break;
    case 0x14:assert(stc_wait&&n==1);break;
    case 0x33:assert(measured&&n==2&&d[1]==1);break;
    default:assert(!"No transmit or unsupported command permitted in RX");
    }
    return true;
}
bool furi_hal_i2c_rx(const FuriHalI2cBusHandle* h,uint8_t a,uint8_t* d,size_t n,uint32_t t){
    assert(locked&&reset&&h==&furi_hal_i2c_handle_external&&a==addr&&t==20);
    ++reads;if(scenario==FailRead&&reads==fail_at)return false;
    memset(d,0,n);d[0]=0x80;
    if(n==1){if(cmd==0x14&&scenario!=StuckStc){d[0]|=1;stc_wait=false;}return true;}
    assert(n==8);
    if(cmd==1){assert(identify_arg==0x0f);d[1]=scenario==WrongPart?0x0a:0x0d;identified=d[1]==0x0d;}
    else{assert(cmd==0x33);uint16_t f=frequency+(scenario==BadFrequency?20:0);d[2]=f>>8;d[3]=f;d[5]=scenario==BadPower?88:0;d[7]=scenario==BadLevel?255:37;}
    return true;
}
static void setup(int s,uint8_t a){scenario=s;addr=a;locked=reset=false;analog=true;identified=booted=power_off=measured=stc_wait=false;writes=reads=measurements=fail_at=0;now=0;}
static void tick(Si4713Rx* r){si4713_rx_tick(r,now);now+=50;assert(!locked);if(r->state==SiRxFault||r->state==SiRxOff)assert(!reset&&analog);}
static unsigned finish(Si4713Rx* r){unsigned count=0;while(r->state==SiRxBusy){assert(count++<300);tick(r);}return count;}
int main(void){
    unsigned startup=0,maxw=0,maxr=0;
    for(unsigned a=0;a<2;a++){
        setup(Ok,a?0x22:0xc6);Si4713Rx r={0};assert(si4713_rx_begin(&r,8810,now));startup=finish(&r);
        assert(r.state==SiRxReady&&r.measured==8810&&r.rnl==37&&power_off);
        maxw=writes;maxr=reads;
        for(unsigned i=1;i<RT_FM_BINS;i++){
            assert(si4713_rx_measure(&r,rt_rx_fm_bin(i),now));finish(&r);
            assert(r.state==SiRxReady&&r.measured==rt_rx_fm_bin(i)&&r.rnl==37);
        }
        assert(measurements==100);si4713_rx_stop(&r);assert(!reset&&analog&&!locked);
    }
    puts("PASS receive-only SI4713 all 100 FM channels on both I2C addresses; no nonzero power commands");
    for(unsigned i=0;i<=startup;i++){
        setup(Ok,0xc6);Si4713Rx r={0};assert(si4713_rx_begin(&r,8810,now));
        for(unsigned t=0;t<i;t++)tick(&r);
        si4713_rx_stop(&r);assert(!reset&&analog&&!locked);unsigned w=writes;
        for(unsigned t=0;t<10;t++)tick(&r);
        assert(w==writes);
    }
    for(int s=Absent;s<=BadLevel;s++){setup(s,0xc6);Si4713Rx r={0};assert(si4713_rx_begin(&r,8810,now));finish(&r);assert(r.state==SiRxFault&&!reset&&analog);}
    for(unsigned i=1;i<=maxw;i++){setup(FailWrite,0xc6);fail_at=i;Si4713Rx r={0};assert(si4713_rx_begin(&r,8810,now));finish(&r);assert(r.state==SiRxFault&&!reset&&analog);}
    for(unsigned i=1;i<=maxr;i++){setup(FailRead,0xc6);fail_at=i;Si4713Rx r={0};assert(si4713_rx_begin(&r,8810,now));finish(&r);assert(r.state==SiRxFault&&!reset&&analog);}
    setup(Ok,0xc6);Si4713Rx r={0};now=UINT32_MAX-100;assert(si4713_rx_begin(&r,10790,now));finish(&r);assert(r.state==SiRxReady);si4713_rx_stop(&r);
    puts("PASS SI4713 scan cancellation, missing/wrong chip, stuck STC, bad RF/readback, all startup I/O faults, rollover");
}
