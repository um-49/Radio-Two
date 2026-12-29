/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#include "rt_nrf24_rx.h"
#include "rt_protocol.h"
#include <string.h>
enum {ErrNone,ErrIO,ErrVerify,ErrChannel};
enum {Config=0,EnAA=1,EnRxAddr=2,SetupAw=3,SetupRetr=4,RfCh=5,RfSetup=6,Status=7,Rpd=9,RxAddrP0=10,RxPwP0=17,Fifo=23,Dynpd=28,Feature=29};
static const uint8_t address[5]={'R','T','2','4','5'};
/* SPI command allowlist: read registers/payload, configure RX, flush stale
   FIFOs, clear status. No W_TX_PAYLOAD or ACK-payload command. */
static bool trx(const RtNrfIo* io,const uint8_t* tx,uint8_t* rx,size_t n){
    return io&&io->transfer&&n&&io->transfer(io->context,tx,rx,n)&&rx[0]!=0xff;
}
static bool read_reg(const RtNrfIo* io,uint8_t reg,uint8_t* p,size_t n){
    if(!n||n>5)return false;
    uint8_t tx[6]={reg},rx[6]={0};
    if(!trx(io,tx,rx,n+1))return false;
    memcpy(p,rx+1,n);return true;
}
static bool write_reg(const RtNrfIo* io,uint8_t reg,const uint8_t* p,size_t n){
    if(!n||n>5)return false;
    uint8_t tx[6]={0},rx[6]={0};tx[0]=(uint8_t)(0x20|reg);memcpy(tx+1,p,n);
    return trx(io,tx,rx,n+1);
}
static bool write1(const RtNrfIo* io,uint8_t reg,uint8_t v){return write_reg(io,reg,&v,1);}
static bool check1(const RtNrfIo* io,uint8_t reg,uint8_t expected){
    uint8_t v;return read_reg(io,reg,&v,1)&&v==expected;
}
static bool command(const RtNrfIo* io,uint8_t c){uint8_t rx;return trx(io,&c,&rx,1);}
bool rt_nrf24_power_down(const RtNrfIo* io){
    /* Caller must hold CE low or (during dual-CC1101 preparation) leave
       shared GDO0/CE as input with a pull-down. All auto ACK disabled. */
    uint8_t cfg;
    if(!read_reg(io,Config,&cfg,1)||(cfg&0x80))return false;
    return write1(io,Config,0x0c)&&check1(io,Config,0x0c)&&
        write1(io,EnAA,0)&&check1(io,EnAA,0)&&command(io,0xe1);
}
const char* rt_nrf24_error(uint8_t code){
    switch(code){case ErrIO:return "NRF24 SPI error";case ErrVerify:return "NRF24 check failed";case ErrChannel:return "Invalid RX channel";default:return "NRF24 unavailable";}
}
static void fail(RtNrfRx* r,uint8_t err){
    if(r->io.ce)r->io.ce(r->io.context,false);
    (void)rt_nrf24_power_down(&r->io);r->state=NrfFault;r->error=err;
}
bool rt_nrf24_begin(RtNrfRx* r,const RtNrfIo* io,RtNrfMode mode,uint8_t ch,uint32_t now){
    if(!r||!io||!io->ce||!io->transfer||ch>=RT_NRF_CHANNELS||mode>NrfPacket)return false;
    memset(r,0,sizeof(*r));r->io=*io;r->mode=mode;r->channel=ch;r->at=now;
    io->ce(io->context,false);
    if(!rt_nrf24_power_down(io)){fail(r,ErrVerify);return false;}
    const uint8_t pipe=mode==NrfPacket?1:0;
    uint8_t addr[5];
    if(!write1(io,EnRxAddr,pipe)||!write1(io,SetupAw,3)||!write1(io,SetupRetr,0)||
       !write1(io,RfCh,ch)||!write1(io,RfSetup,0)||!write1(io,Dynpd,0)||!write1(io,Feature,0)||
       !write_reg(io,RxAddrP0,address,5)||!write1(io,RxPwP0,RT_NRF_PAYLOAD)||
       !command(io,0xe2)||!command(io,0xe1)||!write1(io,Status,0x70)||
       !write1(io,Config,0x0f)){
        fail(r,ErrIO);return false;
    }
    if(!check1(io,Config,0x0f)||!check1(io,EnAA,0)||!check1(io,EnRxAddr,pipe)||
       !check1(io,SetupAw,3)||!check1(io,SetupRetr,0)||!check1(io,RfCh,ch)||
       !check1(io,RfSetup,0)||!check1(io,Dynpd,0)||!check1(io,Feature,0)||
       !check1(io,RxPwP0,RT_NRF_PAYLOAD)||!read_reg(io,RxAddrP0,addr,5)||memcmp(addr,address,5)){
        fail(r,ErrVerify);return false;
    }
    r->state=NrfWaiting;return true;
}
void rt_nrf24_stop(RtNrfRx* r){
    if(r->io.ce)r->io.ce(r->io.context,false);
    if(r->state!=NrfOff)(void)rt_nrf24_power_down(&r->io);
    memset(r,0,sizeof(*r));
}
void rt_nrf24_tick(RtNrfRx* r,uint32_t now,uint32_t wait_ticks){
    if(r->state==NrfWaiting&&now-r->at>=wait_ticks){r->io.ce(r->io.context,true);r->state=NrfActive;}
}
bool rt_nrf24_tune(RtNrfRx* r,uint8_t ch){
    if(r->state!=NrfActive||ch>=RT_NRF_CHANNELS)return false;
    r->io.ce(r->io.context,false);
    if(!check1(&r->io,Config,0x0f)||!check1(&r->io,EnAA,0)||
       !write1(&r->io,RfCh,ch)||!check1(&r->io,RfCh,ch)||
       !command(&r->io,0xe2)||!write1(&r->io,Status,0x70)){
        fail(r,ErrVerify);return false;
    }
    r->channel=ch;r->io.ce(r->io.context,true);return true;
}
bool rt_nrf24_sample(RtNrfRx* r,bool* hit){
    if(r->state!=NrfActive||r->mode!=NrfEnergy||!hit)return false;
    uint8_t v;
    if(!check1(&r->io,Config,0x0f)||!check1(&r->io,EnAA,0)||
       !read_reg(&r->io,Rpd,&v,1)||(v&0xfe)){
        fail(r,ErrVerify);return false;
    }
    *hit=(v&1)!=0;
    /* Caller cycles CE / channel to start a new independent observation. */
    return true;
}
bool rt_nrf24_decode(const uint8_t f[RT_NRF_PAYLOAD],char text[RT_NRF_TEXT_MAX+1]){
    if(memcmp(f,"RT25",4)||!f[4]||f[4]>RT_NRF_TEXT_MAX)return false;
    uint32_t crc=0;for(unsigned i=0;i<4;i++)crc|=(uint32_t)f[28+i]<<(8*i);
    if(crc!=rt_crc32(f,28))return false;
    for(unsigned i=0;i<f[4];i++)if(f[5+i]<32||f[5+i]>126)return false;
    for(unsigned i=5+f[4];i<28;i++)if(f[i])return false;
    memcpy(text,f+5,f[4]);text[f[4]]=0;return true;
}
bool rt_nrf24_poll(RtNrfRx* r,char text[RT_NRF_TEXT_MAX+1],uint8_t* received){
    if(r->state!=NrfActive||r->mode!=NrfPacket||!received)return false;
    *received=0;
    if(!check1(&r->io,Config,0x0f)||!check1(&r->io,EnAA,0)){fail(r,ErrVerify);return false;}
    /* FIFO is at most three packets. Process only the app's fixed address
       and protocol; no promiscuous payload capture or acknowledgements. */
    for(unsigned i=0;i<3;i++){
        uint8_t fifo;
        if(!read_reg(&r->io,Fifo,&fifo,1)){fail(r,ErrIO);return false;}
        if(fifo&1)break;
        uint8_t tx[33]={0x61},rx[33]={0};
        if(!trx(&r->io,tx,rx,sizeof(tx))){fail(r,ErrIO);return false;}
        if(rt_nrf24_decode(rx+1,text))++*received;
    }
    if(!write1(&r->io,Status,0x40)){fail(r,ErrIO);return false;}
    return true;
}
