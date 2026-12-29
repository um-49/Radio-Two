/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#pragma once
#include "furi_hal.h"
typedef struct {const GpioPin* cs;} FuriHalSpiBusHandle;
extern const FuriHalSpiBusHandle furi_hal_spi_bus_handle_external;
void furi_hal_spi_bus_handle_init(const FuriHalSpiBusHandle*);
void furi_hal_spi_bus_handle_deinit(const FuriHalSpiBusHandle*);
void furi_hal_spi_acquire(const FuriHalSpiBusHandle*);
void furi_hal_spi_release(const FuriHalSpiBusHandle*);
bool furi_hal_spi_bus_trx(const FuriHalSpiBusHandle*,const uint8_t*,uint8_t*,size_t,uint32_t);
