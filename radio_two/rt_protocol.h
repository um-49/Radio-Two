/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define RT_TEXT_MAX 1000u
#define RT_FRAME_SIZE (RT_TEXT_MAX + 10u)

uint32_t rt_crc32(const uint8_t* p, size_t n);
/* Existing RT04 wire format. No new buffer or dynamic allocation. */
size_t rt_text_encode(uint8_t frame[RT_FRAME_SIZE], const char* text, size_t n);
bool rt_text_feed(uint8_t frame[RT_FRAME_SIZE], size_t* received, size_t* expected, uint8_t byte);
void rt_text_reset(size_t* received, size_t* expected);
/* Unsigned subtraction permits tick rollover. */
void rt_text_expire(size_t* received, size_t* expected, uint32_t now, uint32_t last_rx, uint32_t gap);
