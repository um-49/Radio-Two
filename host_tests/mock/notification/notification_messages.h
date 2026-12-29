/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#pragma once
typedef struct {int unused;} NotificationApp;
#define RECORD_NOTIFICATION "notification"
static const int sequence_single_vibro=1;
static inline NotificationApp* furi_record_open(const char* record){(void)record;static NotificationApp n;return &n;}
static inline void furi_record_close(const char* record){(void)record;}
static inline void notification_message(NotificationApp* n,const int* seq){(void)n;(void)seq;}
