/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define RT_SUB_BANDS 3u
#define RT_SUB_BINS 64u
#define RT_FM_BINS 100u
#define RT_RX_SLOTS 3u
#define RT_RX_PRESET_BYTES 26u
typedef struct { uint32_t lo, hi; } RtRxBand;
extern const RtRxBand rt_rx_bands[RT_SUB_BANDS];
typedef struct { uint32_t sub[RT_RX_SLOTS]; uint16_t fm[RT_RX_SLOTS]; } RtRxPresets;
int rt_rx_band(uint32_t hz);
uint32_t rt_rx_bin_hz(unsigned band, unsigned bin);
uint32_t rt_rx_sub_step(uint32_t hz, int direction);
uint16_t rt_rx_fm_step(uint16_t frequency, int direction);
uint16_t rt_rx_fm_bin(unsigned bin);
bool rt_rx_fm_valid(uint16_t frequency);
uint8_t rt_rx_rssi_scale(int dbm);
uint8_t rt_rx_rnl_scale(uint8_t dbuv);
bool rt_rx_notify_new(bool have_previous,uint32_t previous,uint32_t current,uint32_t now,uint32_t previous_at,uint32_t interval);
void rt_rx_presets_default(RtRxPresets* p);
void rt_rx_presets_encode(const RtRxPresets* p,uint8_t out[RT_RX_PRESET_BYTES]);
bool rt_rx_presets_decode(RtRxPresets* p,const uint8_t* in,size_t n);

uint32_t rt_rx_sub_fine_step(uint32_t hz,int direction);
