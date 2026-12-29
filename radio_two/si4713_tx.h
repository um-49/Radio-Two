/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

/* Frequencies in 10 kHz; ordinary Canadian FM channel centres. */
#define FM_MIN_FREQ 8810u
#define FM_MAX_FREQ 10790u
#define FM_STEP_FREQ 20u
#define FM_TEST_LEVEL 88u
/* Maximum specified output-voltage setting; bench use only. */
#define FM_FULL_LEVEL 115u

typedef enum {
    FmOff, FmStarting, FmOn, FmFault,
} FmState;

/* This policy controls only Radio Two's SI4713 driver. It is not RF
 * certification, an authorization, or a hardware isolation switch. */
typedef enum {
    FmModeLocked = 0, FmModeTest, FmModeEmergency, FmModeFullRange,
} FmMode;

typedef enum {
    FmErrNone, FmErrFrequency, FmErrBus, FmErrAddress, FmErrWrite,
    FmErrRead, FmErrChip, FmErrTimeout, FmErrPart, FmErrVerify, FmErrLocked,
} FmError;

typedef struct {
    uint32_t phase_at, start_at, last_tick_at;
    uint16_t frequency;
    uint8_t address, stage, phase, state, error, mode, session_mode;
    uint8_t target_power, reported_power, antenna_cap, audio_flags;
    int8_t audio_level;
    bool audio_valid;
    bool reset_owned;
    /* Retained diagnostics only; the live session state stays locked on fault. */
    uint16_t fault_frequency;
    uint8_t fault_mode, fault_expected_power, fault_reported_power;
    bool fault_readback;
} Si4713Tx;

uint8_t si4713_tx_power_for_mode(uint8_t mode);
uint8_t si4713_tx_next_normal_mode(uint8_t mode);
bool si4713_tx_mode_allows(uint8_t mode);
void si4713_tx_select_mode(Si4713Tx* tx, uint8_t mode);
bool si4713_tx_valid_frequency(uint16_t frequency);
bool si4713_tx_begin(Si4713Tx* tx, uint16_t frequency, uint32_t now);
void si4713_tx_tick(Si4713Tx* tx, uint32_t now);
void si4713_tx_stop(Si4713Tx* tx);

const char* si4713_tx_stage_text(uint8_t stage);
