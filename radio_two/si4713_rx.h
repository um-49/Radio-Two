/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef enum { SiRxOff,SiRxBusy,SiRxReady,SiRxFault } SiRxState;
typedef struct {
    uint32_t stage_at;
    uint16_t requested, measured;
    uint8_t address,stage,phase,state,error,rnl;
    bool reset_owned;
} Si4713Rx;
/* TX_TUNE_MEASURE only: after mandatory RF-off. Never sends nonzero power. */
bool si4713_rx_begin(Si4713Rx* rx,uint16_t frequency,uint32_t now);
bool si4713_rx_measure(Si4713Rx* rx,uint16_t frequency,uint32_t now);
void si4713_rx_tick(Si4713Rx* rx,uint32_t now);
void si4713_rx_stop(Si4713Rx* rx);
const char* si4713_rx_error(uint8_t error);
