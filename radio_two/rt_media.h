/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Decimal MB as shown in the app. Whole-file sizes, not decoded sample sizes. */
#define RT_TRANSFER_MAX_BYTES 1690000u
#define RT_PLAYBACK_MAX_BYTES 108000000u
typedef enum { RtMediaUnknown, RtMediaWav, RtMediaFlac, RtMediaMp3 } RtMediaKind;
typedef bool (*RtReadAt)(void* ctx,uint32_t offset,uint8_t* buffer,size_t size);
typedef struct {
    uint32_t rate, offset, bytes;
    uint16_t channels,bits;
} RtWave;

RtMediaKind rt_media_detect(const uint8_t* header,size_t length);
bool rt_media_allowed(RtMediaKind kind,uint64_t size,bool transfer);
bool rt_wave_parse(RtReadAt read,void* ctx,uint64_t total,RtWave* wave);
const char* rt_media_name(RtMediaKind kind);
/* RA5 keeps its original WAV start (kind 0); FLAC uses kind 1. */
RtMediaKind rt_file_kind(uint8_t wire_kind);
bool rt_retry_due(uint32_t now,uint32_t last,uint32_t interval);
