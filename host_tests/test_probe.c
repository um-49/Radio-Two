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
#include "si4713_probe.h"

const FuriHalI2cBusHandle furi_hal_i2c_handle_external={1};
const GpioPin gpio_ext_pc0={0},gpio_ext_pc1={1},gpio_ext_pc3={3};
static bool locked, rst, analog;
static unsigned writes, reads, checks;
static unsigned scenario;
enum {OK63,OK11,NOACK,BUSLOW,WRITEFAIL,READFAIL,TIMEOUT,ERR,WRONG,DELAYED,FULLREADFAIL};

void furi_delay_ms(uint32_t ms){assert(ms<=20);}
void furi_hal_gpio_write(const GpioPin* p,bool value){assert(locked && p->id==3);rst=value;}
void furi_hal_gpio_init(const GpioPin* p,GpioMode m,GpioPull pull,GpioSpeed speed){
    assert(locked && p->id==3 && pull==GpioPullNo && speed==GpioSpeedLow);
    analog=m==GpioModeAnalog;
    if(analog)assert(!rst);
}
bool furi_hal_gpio_read(const GpioPin* p){assert(locked && p->id!=3);return scenario!=BUSLOW;}
void furi_hal_i2c_acquire(const FuriHalI2cBusHandle* b){assert(b==&furi_hal_i2c_handle_external && !locked);locked=true;}
void furi_hal_i2c_release(const FuriHalI2cBusHandle* b){assert(b==&furi_hal_i2c_handle_external && locked && analog && !rst);locked=false;}
bool furi_hal_i2c_is_device_ready(const FuriHalI2cBusHandle* b,uint8_t a,uint32_t t){
    assert(b==&furi_hal_i2c_handle_external && locked && rst && t==20);
    ++checks;assert(a==0xc6 || a==0x22);
    if(scenario==NOACK)return false;
    return scenario==OK11?a==0x22:a==0xc6;
}
bool furi_hal_i2c_tx(const FuriHalI2cBusHandle* b,uint8_t a,const uint8_t* data,size_t n,uint32_t t){
    assert(b==&furi_hal_i2c_handle_external && locked && rst && t==20);
    assert(a==(scenario==OK11?0x22:0xc6));
    const uint8_t allowed[]={0x01,0x0f,0x50};
    assert(n==sizeof allowed && !memcmp(data,allowed,n));
    ++writes;return scenario!=WRITEFAIL;
}
bool furi_hal_i2c_rx(const FuriHalI2cBusHandle* b,uint8_t a,uint8_t* data,size_t n,uint32_t t){
    assert(b==&furi_hal_i2c_handle_external && locked && rst && t==20);
    assert(a==(scenario==OK11?0x22:0xc6));++reads;
    if(scenario==READFAIL || (scenario==FULLREADFAIL && n==8))return false;
    if(n==1){*data=scenario==ERR?0xc0:scenario==TIMEOUT||(scenario==DELAYED&&reads<4)?0:0x80;return true;}
    assert(n==8);
    const uint8_t id[]={0x80,scenario==WRONG?0x0c:0x0d,'2','0',0,0,'A',4};
    memcpy(data,id,8);return true;
}
int main(void){
    const Si4713ProbeCode expected[]={Si4713ProbeOk,Si4713ProbeOk,Si4713ProbeNoAck,
        Si4713ProbeBusLow,Si4713ProbeWriteFailed,Si4713ProbeReadFailed,Si4713ProbeTimeout,
        Si4713ProbeChipError,Si4713ProbeWrongPart,Si4713ProbeOk,Si4713ProbeReadFailed};
    for(scenario=0;scenario<sizeof(expected)/sizeof(expected[0]);++scenario){
        locked=rst=false;analog=true;writes=reads=checks=0;
        Si4713ProbeResult r=si4713_probe();
        assert(r.code==expected[scenario] && !locked && !rst && analog);
        assert(writes<=1 && reads<=50 && checks<=2);
        if(r.code==Si4713ProbeOk)assert(r.part==13 && r.address==(scenario==OK11?0x11:0x63) && r.library_id==4);
        if(scenario==BUSLOW||scenario==NOACK)assert(writes==0);
        if(scenario==TIMEOUT||scenario==READFAIL)assert(reads==25);
        printf("PASS scenario %u\n",scenario);
    }
}
