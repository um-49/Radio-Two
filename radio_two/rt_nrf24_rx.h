/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define RT_NRF_CHANNELS 84u /* 2400–2483 MHz, receive only */
#define RT_NRF_PAYLOAD 32u
#define RT_NRF_TEXT_MAX 23u
typedef struct {
    void* context;
    bool (*transfer)(void*,const uint8_t*,uint8_t*,size_t);
    void (*ce)(void*,bool);
} RtNrfIo;
typedef enum {NrfOff,NrfWaiting,NrfActive,NrfFault} RtNrfState;
typedef enum {NrfEnergy,NrfPacket} RtNrfMode;
typedef struct {
    RtNrfIo io;
    uint32_t at;
    uint8_t state,mode,channel,error;
} RtNrfRx;
bool rt_nrf24_power_down(const RtNrfIo* io);
bool rt_nrf24_begin(RtNrfRx* r,const RtNrfIo* io,RtNrfMode mode,uint8_t channel,uint32_t now);
void rt_nrf24_stop(RtNrfRx* r);
void rt_nrf24_tick(RtNrfRx* r,uint32_t now,uint32_t wait_ticks);
bool rt_nrf24_tune(RtNrfRx* r,uint8_t ch);
bool rt_nrf24_sample(RtNrfRx* r,bool* hit);
bool rt_nrf24_poll(RtNrfRx* r,char text[RT_NRF_TEXT_MAX+1],uint8_t* received);
bool rt_nrf24_decode(const uint8_t frame[RT_NRF_PAYLOAD],char text[RT_NRF_TEXT_MAX+1]);
const char* rt_nrf24_error(uint8_t code);
