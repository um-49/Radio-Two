/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <gui/view_dispatcher.h>
#include <storage/storage.h>
typedef struct RtReceiver RtReceiver;
typedef void (*RtRxListen)(void* context,bool external,bool dual);
RtReceiver* rt_receiver_alloc(ViewDispatcher* vd,Storage* storage,uint32_t menu_id,uint32_t view_id,uint32_t presets_id,uint32_t main_id,RtRxListen listen,void* context);
void rt_receiver_free(RtReceiver* r);
void rt_receiver_open(RtReceiver* r);
void rt_receiver_tick(RtReceiver* r,uint32_t now);
bool rt_receiver_busy(const RtReceiver* r);
bool rt_receiver_hold_dual_listener(RtReceiver* r);
void rt_receiver_release_dual_listener(RtReceiver* r);

void rt_receiver_packet_alert(RtReceiver* r,uint32_t now);
void rt_receiver_stop_alert(RtReceiver* r);
