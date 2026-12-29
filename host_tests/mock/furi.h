/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
void furi_delay_ms(uint32_t ms);
uint32_t furi_ms_to_ticks(uint32_t ms);
#define UNUSED(x) ((void)(x))
#define EXT_PATH(x) "/ext/" x

uint32_t furi_get_tick(void);

uint32_t furi_kernel_get_tick_frequency(void);
