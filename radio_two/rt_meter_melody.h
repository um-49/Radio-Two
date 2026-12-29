/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#pragma once
#include <stdint.h>
extern const uint16_t rt_meter_step_ms, rt_meter_gate_ms;
extern const uint8_t rt_meter_note_count;
uint8_t rt_meter_midi_note(uint8_t i);
float rt_meter_note_hz(uint8_t i);
