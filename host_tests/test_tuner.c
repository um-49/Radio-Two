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
#include "si4703_rx.h"
#include "rt_rx_math.h"
const FuriHalI2cBusHandle furi_hal_i2c_handle_external={1};
const GpioPin gpio_ext_pc0={0},gpio_ext_pc1={1},gpio_ext_pc3={3};
enum Fault { NoFault,BusLow,Absent,WrongPart,StcNever,WrongTune,FailWrite,FailRead };
static enum Fault scenario;
static bool locked,reset,analog,sda_low,open_drain,oscillator,powered;
static unsigned reads,writes,fail_at;
static uint16_t regs[16];
static uint32_t now;
uint32_t furi_ms_to_ticks(uint32_t n){return n;}
void furi_delay_ms(uint32_t n){assert(n<=10);}
void furi_hal_gpio_write(const GpioPin* p,bool v){
    if(p->id==1){assert(locked);sda_low=!v;return;}
    assert(p->id==3);
    if(v)assert(locked&&sda_low&&open_drain&&!analog);
    reset=v;
    if(!v){oscillator=powered=false;memset(regs,0,sizeof(regs));regs[0]=scenario==WrongPart?0x5555:0x1242;regs[1]=0x1200;}
}
void furi_hal_gpio_init(const GpioPin* p,GpioMode m,GpioPull pull,GpioSpeed speed){
    assert(pull==GpioPullNo&&speed==GpioSpeedLow);
    if(p->id==1){assert(locked&&m==GpioModeOutputOpenDrain);open_drain=true;return;}
    assert(p->id==3);analog=m==GpioModeAnalog;if(analog)assert(!reset);
}
bool furi_hal_gpio_read(const GpioPin* p){assert(locked&&p->id<2);return scenario!=BusLow;}
void furi_hal_i2c_acquire(const FuriHalI2cBusHandle* h){assert(h==&furi_hal_i2c_handle_external&&!locked);locked=true;}
void furi_hal_i2c_release(const FuriHalI2cBusHandle* h){assert(h==&furi_hal_i2c_handle_external&&locked);locked=false;open_drain=false;}
bool furi_hal_i2c_tx(const FuriHalI2cBusHandle* h,uint8_t a,const uint8_t* d,size_t n,uint32_t t){
    assert(locked&&reset&&h==&furi_hal_i2c_handle_external&&a==0x20&&t==20&&n<=12&&!(n%2));
    ++writes;if(scenario==FailWrite&&writes==fail_at)return false;
    for(unsigned i=0;i<n/2;i++)regs[2+i]=((uint16_t)d[2*i]<<8)|d[2*i+1];
    if(n==12&&(regs[7]&0x8000))oscillator=true;
    if(regs[2]&1){assert(oscillator);powered=true;regs[1]=0x1253;}
    if(regs[3]&0x8000){
        assert(powered&&!(regs[2]&0x4000)); /* muted during tune */
        if(scenario!=StcNever){regs[10]=0x4000|0x0100|42;regs[11]=(regs[3]&1023)+(scenario==WrongTune?1:0);}
    }else regs[10]&=(uint16_t)~0x4000;
    return true;
}
bool furi_hal_i2c_rx(const FuriHalI2cBusHandle* h,uint8_t a,uint8_t* d,size_t n,uint32_t t){
    assert(locked&&reset&&h==&furi_hal_i2c_handle_external&&a==0x20&&t==20&&n==32);
    ++reads;if(scenario==Absent||(scenario==FailRead&&reads==fail_at))return false;
    for(unsigned i=0;i<16;i++){uint16_t v=regs[(i+10)%16];d[2*i]=v>>8;d[2*i+1]=v;}
    return true;
}
static void setup(enum Fault s){scenario=s;locked=reset=sda_low=open_drain=oscillator=powered=false;analog=true;reads=writes=fail_at=0;now=0;memset(regs,0,sizeof(regs));}
static void tick(Si4703Rx* r){si4703_rx_tick(r,now);now+=50;assert(!locked);if(r->state==TunerFault||r->state==TunerOff)assert(!reset&&analog);}
static unsigned finish(Si4703Rx* r){unsigned count=0;while(r->state==TunerBusy){assert(count++<300);tick(r);}return count;}
int main(void){
    setup(NoFault);Si4703Rx r={0};assert(si4703_rx_begin(&r,8810,now));unsigned startup=finish(&r);
    assert(r.state==TunerReady&&r.measured==8810&&r.volume==1&&r.stereo&&r.rssi==42&&(regs[2]&0x4000));
    const unsigned maxw=writes,maxr=reads;
    for(unsigned i=1;i<RT_FM_BINS;i++){
        assert(si4703_rx_tune(&r,rt_rx_fm_bin(i),now));finish(&r);
        assert(r.state==TunerReady&&r.measured==rt_rx_fm_bin(i)&&regs[11]==(rt_rx_fm_bin(i)-8750u)/20u);
    }
    for(unsigned i=0;i<=15;i++){assert(si4703_rx_volume(&r,i));assert((regs[5]&15)==i&&r.volume==i);}
    assert(!si4703_rx_volume(&r,16));si4703_rx_stop(&r);assert(!reset&&analog);
    puts("PASS optional SI4703 tuner ID, oscillator, muted tuning, all 100 channels, stereo/RSSI, 16 volume levels");
    for(unsigned i=0;i<=startup;i++){
        setup(NoFault);Si4703Rx x={0};assert(si4703_rx_begin(&x,8810,now));for(unsigned j=0;j<i;j++)tick(&x);si4703_rx_stop(&x);assert(!reset&&analog&&!locked);
    }
    for(enum Fault s=BusLow;s<=WrongTune;s++){setup(s);Si4703Rx x={0};assert(si4703_rx_begin(&x,8810,now));finish(&x);assert(x.state==TunerFault&&!reset&&analog);}
    for(unsigned i=1;i<=maxw;i++){setup(FailWrite);fail_at=i;Si4703Rx x={0};assert(si4703_rx_begin(&x,8810,now));finish(&x);assert(x.state==TunerFault&&!reset&&analog);}
    for(unsigned i=1;i<=maxr;i++){setup(FailRead);fail_at=i;Si4703Rx x={0};assert(si4703_rx_begin(&x,8810,now));finish(&x);assert(x.state==TunerFault&&!reset&&analog);}
    setup(NoFault);now=UINT32_MAX-100;Si4703Rx x={0};assert(si4703_rx_begin(&x,10790,now));finish(&x);assert(x.state==TunerReady);
    scenario=Absent;for(unsigned i=0;i<8;i++)tick(&x);assert(x.state==TunerFault&&!reset&&analog);
    puts("PASS SI4703 cancellation, missing/wrong chip, failed/stalled tune, every startup I/O fault, active disconnect, rollover");
}
