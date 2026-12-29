/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#define RT_INTRO_END_MS 11500u
#define RT_INTRO_SPLASH_MS 10800u
#define RT_INTRO_FADE_MS 10600u
#define RT_INTRO_BITMAP_SIZE 1024u
#define RT_INTRO_PACKED_MAX 1032u
typedef struct {uint16_t ms,len;uint32_t offset;} RtIntroFrame;
typedef struct {uint16_t ms;uint8_t midi,velocity;} RtIntroNote;
extern const RtIntroFrame rt_intro_frames[];
extern const uint16_t rt_intro_frame_count;
extern const uint32_t rt_intro_frame_data_size;
extern const RtIntroNote rt_intro_notes[];
extern const uint16_t rt_intro_note_count;
float rt_intro_note_hz(uint8_t midi);
// Strict PackBits decoder: reject malformed or truncated frames.
bool rt_intro_unpack(const uint8_t* src,size_t size,uint8_t* dst);
uint16_t rt_intro_frame_at(uint32_t ms);
uint16_t rt_intro_note_at(uint32_t ms);
float rt_intro_volume(uint8_t velocity,uint32_t ms);
