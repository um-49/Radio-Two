/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#include "rt_dual_bus.h"
#include <furi.h>
#include <furi_hal.h>
#include <furi_hal_resources.h>
#include <string.h>
#define SPI_MS 20u
static bool nrf_transfer(void* ctx,const uint8_t* tx,uint8_t* rx,size_t n){
    RtDualBus* b=ctx;if(!b->nrf_init||!n||n>33)return false;
    furi_hal_spi_acquire(&b->nrf_handle);
    bool ok=furi_hal_spi_bus_trx(&b->nrf_handle,tx,rx,n,SPI_MS);
    furi_hal_spi_release(&b->nrf_handle);return ok;
}
static void nrf_ce(void* ctx,bool high){
    RtDualBus* b=ctx;if(b->ce_owned)furi_hal_gpio_write(&gpio_ext_pb2,high);
}
static bool cc_transfer(const uint8_t* tx,uint8_t* rx,size_t n){
    const FuriHalSpiBusHandle* h=&furi_hal_spi_bus_handle_external;
    furi_hal_spi_acquire(h);
    bool ready=false;
    /* CC1101 MISO stays high until SPI is ready. Bound the wait. */
    for(unsigned i=0;i<16;i++){
        if(!furi_hal_gpio_read(&gpio_ext_pa6)){ready=true;break;}
        furi_delay_ms(1);
    }
    bool ok=ready&&furi_hal_spi_bus_trx(h,tx,rx,n,SPI_MS);
    furi_hal_spi_release(h);
    return ok&&!(rx[0]&0x80);
}
static bool cc_read(uint8_t cmd,uint8_t* value){
    const uint8_t tx[2]={cmd,0};uint8_t rx[2]={0};
    if(!cc_transfer(tx,rx,sizeof(tx)))return false;
    *value=rx[1];return true;
}
static bool cc_idle_hiz(void){
    uint8_t part,version,marc,gdo;
    if(!cc_read(0xf0,&part)||!cc_read(0xf1,&version)||part!=0||!version||version==255)return false;
    const uint8_t idle[]={0x36},set[]={0x02,0x2e};uint8_t rx[2];
    if(!cc_transfer(idle,rx,1))return false;
    bool ready=false;
    for(unsigned i=0;i<4;i++){
        if(!cc_read(0xf5,&marc))return false;
        if((marc&0x1f)==1){ready=true;break;}
        furi_delay_ms(1);
    }
    return ready&&cc_transfer(set,rx,2)&&cc_read(0x82,&gdo)&&gdo==0x2e;
}
static void prepare_handles(RtDualBus* b){
    /* Never drive the shared line until CC1101 is confirmed high-Z. */
    furi_hal_gpio_init(&gpio_ext_pb2,GpioModeInput,GpioPullDown,GpioSpeedLow);
    b->nrf_handle=furi_hal_spi_bus_handle_external;
    b->nrf_handle.cs=&gpio_ext_pc3; /* SDK external callback uses handle->cs */
    furi_hal_spi_bus_handle_init(&b->nrf_handle);b->nrf_init=true;
    furi_hal_spi_bus_handle_init(&furi_hal_spi_bus_handle_external);b->cc_init=true;
}
void rt_dual_close(RtDualBus* b){
    if(b->ce_owned){
        furi_hal_gpio_write(&gpio_ext_pb2,false);
        furi_hal_gpio_init(&gpio_ext_pb2,GpioModeAnalog,GpioPullNo,GpioSpeedLow);
    }else if(b->nrf_init||b->cc_init)furi_hal_gpio_init(&gpio_ext_pb2,GpioModeAnalog,GpioPullNo,GpioSpeedLow);
    if(b->cc_init)furi_hal_spi_bus_handle_deinit(&furi_hal_spi_bus_handle_external);
    if(b->nrf_init)furi_hal_spi_bus_handle_deinit(&b->nrf_handle);
    memset(b,0,sizeof(*b));
}
bool rt_dual_nrf_open(RtDualBus* b,RtNrfIo* io){
    if(b->nrf_init||b->cc_init)return false;
    prepare_handles(b);
    if(!cc_idle_hiz()){rt_dual_close(b);return false;}
    furi_hal_gpio_write(&gpio_ext_pb2,false);
    furi_hal_gpio_init(&gpio_ext_pb2,GpioModeOutputPushPull,GpioPullNo,GpioSpeedLow);b->ce_owned=true;
    *io=(RtNrfIo){.context=b,.transfer=nrf_transfer,.ce=nrf_ce};
    return true;
}
bool rt_dual_cc_hold(RtDualBus* b){
    if(b->nrf_init||b->cc_init)return false;
    prepare_handles(b);
    RtNrfIo io={.context=b,.transfer=nrf_transfer,.ce=nrf_ce};
    /* CE is input/pulled low; nRF24 power-down and no auto-ACK verified.
       Then give the ordinary SDK CC1101 driver exclusive PA4/PB2 access. */
    if(!rt_nrf24_power_down(&io)){rt_dual_close(b);return false;}
    furi_hal_spi_bus_handle_deinit(&furi_hal_spi_bus_handle_external);b->cc_init=false;
    return true;
}
