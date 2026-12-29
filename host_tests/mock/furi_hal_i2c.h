/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#pragma once
#include "furi.h"
typedef struct { int id; } FuriHalI2cBusHandle;
void furi_hal_i2c_acquire(const FuriHalI2cBusHandle*);
void furi_hal_i2c_release(const FuriHalI2cBusHandle*);
bool furi_hal_i2c_is_device_ready(const FuriHalI2cBusHandle*, uint8_t, uint32_t);
bool furi_hal_i2c_tx(const FuriHalI2cBusHandle*, uint8_t, const uint8_t*, size_t, uint32_t);
bool furi_hal_i2c_rx(const FuriHalI2cBusHandle*, uint8_t, uint8_t*, size_t, uint32_t);
