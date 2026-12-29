/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#pragma once
#include "furi.h"
typedef struct { int id; } GpioPin;
typedef enum { GpioModeOutputPushPull, GpioModeAnalog, GpioModeOutputOpenDrain, GpioModeInput } GpioMode;
typedef enum { GpioPullNo, GpioPullDown } GpioPull;
typedef enum { GpioSpeedLow } GpioSpeed;
void furi_hal_gpio_write(const GpioPin*, bool);
void furi_hal_gpio_init(const GpioPin*, GpioMode, GpioPull, GpioSpeed);
bool furi_hal_gpio_read(const GpioPin*);

bool furi_hal_speaker_acquire(uint32_t timeout);
void furi_hal_speaker_release(void);
void furi_hal_speaker_start(float frequency,float volume);

void furi_hal_speaker_stop(void);

void furi_hal_speaker_set_volume(float volume);
