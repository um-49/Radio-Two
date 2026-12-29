/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>

typedef struct {
    bool animation;
    bool music;
    bool quick_start;
} RtStartupSettings;

typedef enum {
    RtStartupIntro,
    RtStartupSplash,
    RtStartupDashboard,
} RtStartupMode;

RtStartupSettings rt_startup_settings_decode(const char* saved);
void rt_startup_settings_encode(RtStartupSettings settings,char out[4]);
RtStartupMode rt_startup_mode(RtStartupSettings settings);
