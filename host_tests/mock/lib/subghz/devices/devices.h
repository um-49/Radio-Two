/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <furi_hal.h>
typedef struct SubGhzDevice {bool ext;} SubGhzDevice;
typedef enum {FuriHalSubGhzPresetOok650Async,FuriHalSubGhzPreset2FSKDev238Async} FuriHalSubGhzPreset;
void subghz_devices_init(void);
void subghz_devices_deinit(void);
const SubGhzDevice* subghz_devices_get_by_name(const char*);
bool subghz_devices_begin(const SubGhzDevice*);
void subghz_devices_end(const SubGhzDevice*);
bool subghz_devices_is_connect(const SubGhzDevice*);
bool subghz_devices_is_frequency_valid(const SubGhzDevice*,uint32_t);
void subghz_devices_reset(const SubGhzDevice*);
void subghz_devices_idle(const SubGhzDevice*);
void subghz_devices_sleep(const SubGhzDevice*);
void subghz_devices_load_preset(const SubGhzDevice*,FuriHalSubGhzPreset,uint8_t*);
uint32_t subghz_devices_set_frequency(const SubGhzDevice*,uint32_t);
void subghz_devices_set_rx(const SubGhzDevice*);
float subghz_devices_get_rssi(const SubGhzDevice*);

void subghz_devices_flush_rx(const SubGhzDevice*);
void subghz_devices_set_async_mirror_pin(const SubGhzDevice*,const GpioPin*);
void subghz_devices_start_async_rx(const SubGhzDevice*,void*,void*);
void subghz_devices_stop_async_rx(const SubGhzDevice*);
