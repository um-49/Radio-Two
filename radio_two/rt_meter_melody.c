/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
/* Auto-generated from user-provided MusicForApp.MID. Do not hand edit. */
#include "rt_meter_melody.h"
const uint16_t rt_meter_step_ms=125;
const uint16_t rt_meter_gate_ms=60;
static const uint8_t pitches[]={
    67, 67, 67, 67, 68, 67, 67, 70, 67, 67, 67, 67, 67, 67, 68, 67,
    67, 67, 67, 67, 68, 67, 67, 70, 67, 67, 67, 67, 68, 67, 74, 73,
    67, 67, 67, 67, 68, 67, 67, 70, 67, 67, 67, 67, 67, 67, 68, 67,
    67, 67, 67, 67, 68, 67, 67, 67, 70, 67, 67, 71, 70, 68, 65, 65,
};
const uint8_t rt_meter_note_count=sizeof(pitches)/sizeof(pitches[0]);
uint8_t rt_meter_midi_note(uint8_t i){return i<rt_meter_note_count?pitches[i]:0;}
float rt_meter_note_hz(uint8_t i){
    switch(rt_meter_midi_note(i)){
    case 65:return 349.228231f;
    case 67:return 391.995436f;
    case 68:return 415.304698f;
    case 70:return 466.163762f;
    case 71:return 493.883301f;
    case 73:return 554.365262f;
    case 74:return 587.329536f;
    default:return 0.0f;
    }
}
