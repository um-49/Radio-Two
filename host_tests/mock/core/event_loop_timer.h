/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef struct {int unused;} FuriEventLoop;
typedef enum {FuriEventLoopTimerTypeOnce,FuriEventLoopTimerTypePeriodic} FuriEventLoopTimerType;
typedef void (*FuriEventLoopTimerCallback)(void*);
typedef struct {FuriEventLoopTimerCallback cb;void* context;bool running;uint32_t due;} FuriEventLoopTimer;
FuriEventLoopTimer* furi_event_loop_timer_alloc(FuriEventLoop*,FuriEventLoopTimerCallback,FuriEventLoopTimerType,void*);
void furi_event_loop_timer_start(FuriEventLoopTimer*,uint32_t);
void furi_event_loop_timer_stop(FuriEventLoopTimer*);
void furi_event_loop_timer_free(FuriEventLoopTimer*);
