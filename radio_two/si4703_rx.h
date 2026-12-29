/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef enum { TunerOff,TunerBusy,TunerReady,TunerFault } TunerState;
typedef struct {
    uint32_t at;
    uint16_t reg[16], requested, measured;
    uint8_t state,stage,error,rssi,volume;
    bool reset_owned, stereo;
} Si4703Rx;
bool si4703_rx_begin(Si4703Rx* r,uint16_t f,uint32_t now);
bool si4703_rx_tune(Si4703Rx* r,uint16_t f,uint32_t now);
bool si4703_rx_volume(Si4703Rx* r,uint8_t volume);
void si4703_rx_tick(Si4703Rx* r,uint32_t now);
void si4703_rx_stop(Si4703Rx* r);
const char* si4703_rx_error(uint8_t error);
