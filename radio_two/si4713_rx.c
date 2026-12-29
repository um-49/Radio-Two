/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#include "si4713_rx.h"
#include "rt_rx_math.h"
#include <furi.h>
#include <furi_hal.h>
#include <furi_hal_i2c.h>
#include <furi_hal_i2c_config.h>
#include <furi_hal_resources.h>
#include <string.h>
enum { Reset,Release,Address,Identify,Boot,Oscillator,PowerOff,Measure,Readback };
enum { Send,Cts,GetInt,WaitInt };
enum { ErrNone,ErrBus,ErrAbsent,ErrIO,ErrChip,ErrTimeout,ErrPart,ErrReadback,ErrLevel };
enum { CmdWait,CmdDone,CmdFail };
static const FuriHalI2cBusHandle* const bus=&furi_hal_i2c_handle_external;
#define TIMEOUT 20u
static bool elapsed(uint32_t now,uint32_t at,uint32_t ms){return now-at>=furi_ms_to_ticks(ms);}
const char* si4713_rx_error(uint8_t e){
    switch(e){case ErrBus:return "I2C bus held low";case ErrAbsent:return "SI4713 not found";case ErrIO:return "I2C error";case ErrChip:return "Chip command error";case ErrTimeout:return "Measure timed out";case ErrPart:return "Wrong chip ID";case ErrReadback:return "RF off check failed";case ErrLevel:return "No level reading";default:return "Receiver unavailable";}
}
void si4713_rx_stop(Si4713Rx* r){
    if(r->reset_owned){furi_hal_gpio_write(&gpio_ext_pc3,false);furi_delay_ms(10);furi_hal_gpio_init(&gpio_ext_pc3,GpioModeAnalog,GpioPullNo,GpioSpeedLow);}
    memset(r,0,sizeof(*r));
}
static void fail(Si4713Rx* r,uint8_t e){si4713_rx_stop(r);r->error=e;r->state=SiRxFault;}
static void step(Si4713Rx* r,uint8_t s,uint32_t now){r->stage=s;r->stage_at=now;r->phase=Send;}
bool si4713_rx_begin(Si4713Rx* r,uint16_t f,uint32_t now){
    if(!rt_rx_fm_valid(f)||r->reset_owned)return false;
    memset(r,0,sizeof(*r));r->requested=f;r->state=SiRxBusy;step(r,Reset,now);return true;
}
bool si4713_rx_measure(Si4713Rx* r,uint16_t f,uint32_t now){
    if(r->state!=SiRxReady||!rt_rx_fm_valid(f)||!r->reset_owned)return false;
    r->requested=f;r->state=SiRxBusy;step(r,Measure,now);return true;
}
static uint8_t command(Si4713Rx* r,const uint8_t* c,size_t n,bool tune,uint8_t* out,size_t len){
    uint8_t v=0;
    if(r->phase==Send||r->phase==GetInt){
        const uint8_t ic=0x14;
        if(!furi_hal_i2c_tx(bus,r->address,r->phase==Send?c:&ic,r->phase==Send?n:1,TIMEOUT)){r->error=ErrIO;return CmdFail;}
        r->phase=r->phase==Send?Cts:WaitInt;return CmdWait;
    }
    if(!furi_hal_i2c_rx(bus,r->address,&v,1,TIMEOUT)){r->error=ErrIO;return CmdFail;}
    if(v&0x40){r->error=ErrChip;return CmdFail;}
    if(!(v&0x80))return CmdWait;
    if(r->phase==WaitInt){if(v&1)return CmdDone;r->phase=GetInt;return CmdWait;}
    if(tune){r->phase=GetInt;return CmdWait;}
    if(len&&(!furi_hal_i2c_rx(bus,r->address,out,len,TIMEOUT)||(out[0]&0xc0)!=0x80)){r->error=ErrIO;return CmdFail;}
    return CmdDone;
}
void si4713_rx_tick(Si4713Rx* r,uint32_t now){
    if(r->state!=SiRxBusy)return;
    if(elapsed(now,r->stage_at,2500)){fail(r,ErrTimeout);return;}
    if(r->stage==Reset){
        furi_hal_gpio_write(&gpio_ext_pc3,false);furi_hal_gpio_init(&gpio_ext_pc3,GpioModeOutputPushPull,GpioPullNo,GpioSpeedLow);
        r->reset_owned=true;step(r,Release,now);return;
    }
    if(r->stage==Release&&!elapsed(now,r->stage_at,10))return;
    if(r->stage==Address&&!elapsed(now,r->stage_at,20))return;
    if(r->stage==Oscillator){if(elapsed(now,r->stage_at,500))step(r,PowerOff,now);return;}
    static const uint8_t identify[]={1,0x0f,0x50},boot[]={1,0x12,0x50},off[]={0x31,0,0,0,0},status[]={0x33,1};
    const uint8_t measure[]={0x32,0,(uint8_t)(r->requested>>8),(uint8_t)r->requested,0};
    uint8_t out[8]={0},result=CmdWait;
    furi_hal_i2c_acquire(bus);
    switch(r->stage){
    case Release:
        if(!furi_hal_gpio_read(&gpio_ext_pc0)||!furi_hal_gpio_read(&gpio_ext_pc1)){r->error=ErrBus;result=CmdFail;break;}
        furi_hal_gpio_write(&gpio_ext_pc3,true);step(r,Address,now);break;
    case Address:
        if(furi_hal_i2c_is_device_ready(bus,0xc6,TIMEOUT))r->address=0xc6;
        else if(furi_hal_i2c_is_device_ready(bus,0x22,TIMEOUT))r->address=0x22;
        else{r->error=ErrAbsent;result=CmdFail;break;}
        step(r,Identify,now);break;
    case Identify:
        result=command(r,identify,sizeof(identify),false,out,8);
        if(result==CmdDone){if(out[1]!=0x0d){r->error=ErrPart;result=CmdFail;}else step(r,Boot,now);}break;
    case Boot:result=command(r,boot,sizeof(boot),false,NULL,0);if(result==CmdDone)step(r,Oscillator,now);break;
    case PowerOff:result=command(r,off,sizeof(off),true,NULL,0);if(result==CmdDone)step(r,Measure,now);break;
    case Measure:result=command(r,measure,sizeof(measure),true,NULL,0);if(result==CmdDone)step(r,Readback,now);break;
    case Readback:
        result=command(r,status,sizeof(status),false,out,8);
        if(result==CmdDone){
            uint16_t f=((uint16_t)out[2]<<8)|out[3];
            if(f!=r->requested||out[5]!=0){r->error=ErrReadback;result=CmdFail;}
            else if(out[7]==255){r->error=ErrLevel;result=CmdFail;}
            else{r->measured=f;r->rnl=out[7];r->state=SiRxReady;}
        }break;
    default:r->error=ErrChip;result=CmdFail;break;
    }
    furi_hal_i2c_release(bus);
    if(result==CmdFail)fail(r,r->error);
}
