/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#pragma once
#include <stdint.h>

typedef enum {
    Si4713ProbeOk,
    Si4713ProbeBusLow,
    Si4713ProbeNoAck,
    Si4713ProbeWriteFailed,
    Si4713ProbeReadFailed,
    Si4713ProbeTimeout,
    Si4713ProbeChipError,
    Si4713ProbeWrongPart,
} Si4713ProbeCode;

typedef struct {
    Si4713ProbeCode code;
    uint8_t address;
    uint8_t status;
    uint8_t part;
    uint8_t firmware_major;
    uint8_t firmware_minor;
    uint8_t chip_revision;
    uint8_t library_id;
} Si4713ProbeResult;

Si4713ProbeResult si4713_probe(void);
