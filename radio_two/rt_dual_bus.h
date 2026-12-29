/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#pragma once
#include "rt_nrf24_rx.h"
#include <furi_hal_spi.h>
typedef struct {
    FuriHalSpiBusHandle nrf_handle;
    bool nrf_init,cc_init,ce_owned;
} RtDualBus;
/* Explicit PINGEQUA Extra-7 board only. For nRF24, put CC1101 in
   verified idle/high-Z before taking shared PB2 as CE. */
bool rt_dual_nrf_open(RtDualBus* b,RtNrfIo* io);
bool rt_dual_cc_hold(RtDualBus* b); /* nRF24 powered down, CSN held high */
void rt_dual_close(RtDualBus* b);
