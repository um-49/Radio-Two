/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#include "si4703_rx.h"
#include "rt_rx_math.h"
#include <furi.h>
#include <furi_hal.h>
#include <furi_hal_i2c.h>
#include <furi_hal_i2c_config.h>
#include <furi_hal_resources.h>
#include <string.h>
/* AN230 / Si4702/03-C19. Board with 32.768 kHz crystal, SEN pulled high.
 * 7-bit address 0x10; read starts at 0x0A, write starts at 0x02. */
#define ADDR 0x20u
#define STC 0x4000u
#define TUNE 0x8000u
enum { Reset,Release,Identify,Oscillator,Power,PowerWait,StartTune,WaitSet,ClearTune,WaitClear,Listen };
enum { ErrNone,ErrBus,ErrIO,ErrPart,ErrTimeout,ErrTune };
static const FuriHalI2cBusHandle* const bus=&furi_hal_i2c_handle_external;
static bool elapsed(uint32_t n,uint32_t a,uint32_t ms){return n-a>=furi_ms_to_ticks(ms);}
static void go(Si4703Rx* r,uint8_t s,uint32_t now){r->stage=s;r->at=now;}
const char* si4703_rx_error(uint8_t e){
    switch(e){case ErrBus:return "I2C bus held low";case ErrIO:return "SI4703 not found / I2C";case ErrPart:return "Wrong tuner ID";case ErrTimeout:return "Tune timed out";case ErrTune:return "Tune mismatch";default:return "Tuner unavailable";}
}
void si4703_rx_stop(Si4703Rx* r){
    if(r->reset_owned){furi_hal_gpio_write(&gpio_ext_pc3,false);furi_delay_ms(10);furi_hal_gpio_init(&gpio_ext_pc3,GpioModeAnalog,GpioPullNo,GpioSpeedLow);}
    memset(r,0,sizeof(*r));
}
static void fail(Si4703Rx* r,uint8_t e){si4703_rx_stop(r);r->state=TunerFault;r->error=e;}
static bool read_regs(Si4703Rx* r){
    uint8_t b[32];if(!furi_hal_i2c_rx(bus,ADDR,b,sizeof(b),20))return false;
    for(unsigned i=0;i<16;i++)r->reg[(i+10)%16]=((uint16_t)b[2*i]<<8)|b[2*i+1];
    return true;
}
static bool write_regs(Si4703Rx* r,unsigned last){
    uint8_t b[12]; if(last<2||last>7)return false;
    for(unsigned i=2;i<=last;i++){b[2*(i-2)]=(uint8_t)(r->reg[i]>>8);b[2*(i-2)+1]=(uint8_t)r->reg[i];}
    return furi_hal_i2c_tx(bus,ADDR,b,2*(last-1),20);
}
bool si4703_rx_begin(Si4703Rx* r,uint16_t f,uint32_t now){
    if(!rt_rx_fm_valid(f)||r->reset_owned)return false;
    memset(r,0,sizeof(*r));r->requested=f;r->volume=1;r->state=TunerBusy;go(r,Reset,now);return true;
}
bool si4703_rx_tune(Si4703Rx* r,uint16_t f,uint32_t now){
    if(r->state!=TunerReady||!rt_rx_fm_valid(f))return false;
    r->requested=f;r->state=TunerBusy;go(r,StartTune,now);return true;
}
bool si4703_rx_volume(Si4703Rx* r,uint8_t v){
    if(r->state!=TunerReady||v>15)return false;
    furi_hal_i2c_acquire(bus);
    bool ok=read_regs(r);
    if(ok){r->reg[5]=(r->reg[5]&0xfff0u)|v;ok=write_regs(r,5);}
    furi_hal_i2c_release(bus);
    if(!ok){fail(r,ErrIO);return false;}r->volume=v;return true;
}
void si4703_rx_tick(Si4703Rx* r,uint32_t now){
    if(r->state!=TunerBusy&&r->state!=TunerReady)return;
    if(r->state==TunerBusy&&elapsed(now,r->at,2500)){fail(r,ErrTimeout);return;}
    if(r->stage==Reset){
        furi_hal_gpio_write(&gpio_ext_pc3,false);furi_hal_gpio_init(&gpio_ext_pc3,GpioModeOutputPushPull,GpioPullNo,GpioSpeedLow);
        r->reset_owned=true;go(r,Release,now);return;
    }
    if(r->stage==Release){
        if(!elapsed(now,r->at,10))return;
        /* Force SDIO low only during reset release, open drain; release I2C
           handle restores pins. No other external module may be connected. */
        furi_hal_i2c_acquire(bus);
        if(!furi_hal_gpio_read(&gpio_ext_pc0)||!furi_hal_gpio_read(&gpio_ext_pc1)){
            furi_hal_i2c_release(bus);fail(r,ErrBus);return;
        }
        furi_hal_gpio_write(&gpio_ext_pc1,false);furi_hal_gpio_init(&gpio_ext_pc1,GpioModeOutputOpenDrain,GpioPullNo,GpioSpeedLow);
        furi_delay_ms(1);furi_hal_gpio_write(&gpio_ext_pc3,true);furi_delay_ms(1);
        furi_hal_gpio_write(&gpio_ext_pc1,true);
        furi_hal_i2c_release(bus);go(r,Identify,now);return;
    }
    if(r->stage==Identify&&!elapsed(now,r->at,20))return;
    if(r->stage==Oscillator){if(elapsed(now,r->at,500))go(r,Power,now);return;}
    if(r->stage==PowerWait&&!elapsed(now,r->at,120))return;
    if(r->stage==Listen&&!elapsed(now,r->at,200))return;
    bool ok=true;uint8_t err=ErrIO;
    furi_hal_i2c_acquire(bus);
    if(!read_regs(r)){ok=false;goto end;}
    switch(r->stage){
    case Identify:
        if(r->reg[0]!=0x1242||((r->reg[1]>>6)&15)!=8){err=ErrPart;ok=false;break;}
        r->reg[7]=0x8100;ok=write_regs(r,7);if(ok)go(r,Oscillator,now);break;
    case Power:
        r->reg[2]=0x0001; /* muted until tuned and verified */
        r->reg[4]&=(uint16_t)~0x0800u; /* 75 us deemphasis */
        r->reg[5]=(r->reg[5]&0xff00u)|r->volume; /* band 87.5-108, 200 kHz */
        ok=write_regs(r,5);if(ok)go(r,PowerWait,now);break;
    case PowerWait:
        if(r->reg[0]!=0x1242||((r->reg[1]>>6)&15)!=9){err=ErrPart;ok=false;break;}
        go(r,StartTune,now);break;
    case StartTune:
        if(r->reg[10]&STC)break;
        r->reg[2]&=(uint16_t)~0x4000u;
        r->reg[3]=TUNE|(uint16_t)((r->requested-8750u)/20u);
        ok=write_regs(r,3);if(ok)go(r,WaitSet,now);break;
    case WaitSet:
        if(!(r->reg[10]&STC))break;
        if((r->reg[11]&1023u)!=(r->requested-8750u)/20u){err=ErrTune;ok=false;break;}
        go(r,ClearTune,now);break;
    case ClearTune:
        r->reg[3]&=(uint16_t)~TUNE;ok=write_regs(r,3);if(ok)go(r,WaitClear,now);break;
    case WaitClear:
        if(r->reg[10]&STC)break;
        if((r->reg[11]&1023u)!=(r->requested-8750u)/20u){err=ErrTune;ok=false;break;}
        r->reg[2]|=0x4000u;ok=write_regs(r,2);
        if(ok){r->measured=r->requested;r->state=TunerReady;go(r,Listen,now);}break;
    case Listen:
        if(!(r->reg[2]&1)||(r->reg[11]&1023u)!=(r->measured-8750u)/20u){err=ErrTune;ok=false;break;}
        go(r,Listen,now);break;
    default:ok=false;break;
    }
    if(ok){r->rssi=(uint8_t)r->reg[10];r->stereo=(r->reg[10]&0x0100u)!=0;}
end:
    furi_hal_i2c_release(bus);if(!ok)fail(r,err);
}
