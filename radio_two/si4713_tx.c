/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#include "si4713_tx.h"
#include <furi.h>
#include <furi_hal.h>
#include <furi_hal_i2c.h>
#include <furi_hal_i2c_config.h>
#include <furi_hal_resources.h>
#include <string.h>

#define IO_MS 20u
#define CTS 0x80u
#define ERR 0x40u
#define STC 0x01u
#define START_LIMIT_MS 12000u
#define STAGE_LIMIT_MS 2500u
#define DRIVER_GAP_MS 2500u

enum {
    ResetBegin, ResetRelease, Address, Identify, Boot, Oscillator,
    RfOff, Stereo, AudioDeviation, Unmute, Preemphasis, Tune, VerifyOff, Enable,
    VerifyOn, ActiveWait, Monitor, AudioMonitor,
};
enum { Send, WaitCts, SendStc, WaitStc };
typedef enum { Busy, Done, Failed } CommandResult;
static const FuriHalI2cBusHandle* const bus = &furi_hal_i2c_handle_external;

const char* si4713_tx_stage_text(uint8_t stage) {
    switch(stage) {
    case ResetBegin: case ResetRelease: return "Reset";
    case Address: return "Address";
    case Identify: return "Identify";
    case Boot: case Oscillator: return "FM boot";
    case RfOff: return "RF off";
    case Stereo: case AudioDeviation: case Unmute: case Preemphasis: return "Audio setup";
    case Tune: return "Tune";
    case VerifyOff: return "Off check";
    case Enable: return "RF enable";
    case VerifyOn: case Monitor: return "RF check";
    case AudioMonitor: return "Audio check";
    default: return "Idle";
    }
}

static bool elapsed(uint32_t now, uint32_t then, uint32_t ms) {
    return now - then >= furi_ms_to_ticks(ms);
}

uint8_t si4713_tx_power_for_mode(uint8_t mode) {
    switch(mode) {
    case FmModeTest: case FmModeEmergency: return FM_TEST_LEVEL;
    case FmModeFullRange: return FM_FULL_LEVEL;
    default: return 0u;
    }
}

/* Never enter the maximum-power bench mode by cycling normal modes. */
uint8_t si4713_tx_next_normal_mode(uint8_t mode) {
    return mode == FmModeLocked ? FmModeTest :
           mode == FmModeTest ? FmModeEmergency : FmModeLocked;
}

bool si4713_tx_mode_allows(uint8_t mode) {
    return si4713_tx_power_for_mode(mode) != 0u;
}

bool si4713_tx_valid_frequency(uint16_t frequency) {
    return frequency >= FM_MIN_FREQ && frequency <= FM_MAX_FREQ &&
           (frequency - FM_MIN_FREQ) % FM_STEP_FREQ == 0;
}

/* Always assert reset even when I2C is broken. No I2C lock is needed here.
 * Reset is wired to PC3; a completed reset returns the part to power-down.
 * Release PC3 afterward so it cannot interfere with other external boards.
 * Physical VIN remains supplied and a hardware fault may defeat software stop. */
void si4713_tx_stop(Si4713Tx* tx) {
    if(tx->reset_owned) {
        furi_hal_gpio_write(&gpio_ext_pc3, false);
        furi_delay_ms(10);
        furi_hal_gpio_init(&gpio_ext_pc3, GpioModeAnalog, GpioPullNo, GpioSpeedLow);
    }
    tx->reset_owned = false;
    tx->mode = FmModeLocked;
    tx->session_mode = FmModeLocked;
    tx->last_tick_at = 0;
    tx->state = FmOff;
    tx->error = FmErrNone;
    tx->stage = ResetBegin;
    tx->phase = Send;
    tx->address = 0;
    tx->target_power = tx->reported_power = tx->antenna_cap = tx->audio_flags = 0;
    tx->audio_valid = false;
    tx->audio_level = 0;
    tx->fault_mode = FmModeLocked;
    tx->fault_frequency = 0;
    tx->fault_expected_power = tx->fault_reported_power = 0;
    tx->fault_readback = false;
}

/* Mode changes are non-transmitting. Cancel any earlier session before
 * accepting an explicit selection; unknown values fail closed. */
void si4713_tx_select_mode(Si4713Tx* tx, uint8_t mode) {
    si4713_tx_stop(tx);
    if(si4713_tx_mode_allows(mode)) tx->mode = mode;
}

static void fail(Si4713Tx* tx, FmError err) {
    const uint8_t stage = tx->stage, mode = tx->session_mode;
    const uint16_t read_frequency = tx->fault_frequency;
    const uint8_t expected_power = tx->fault_expected_power, reported_power = tx->fault_reported_power;
    const bool readback = tx->fault_readback;
    si4713_tx_stop(tx);
    tx->fault_mode = mode;
    tx->fault_frequency = read_frequency;
    tx->fault_expected_power = expected_power;
    tx->fault_reported_power = reported_power;
    tx->fault_readback = readback;
    tx->stage = stage;
    tx->state = FmFault;
    tx->error = err;
}

bool si4713_tx_begin(Si4713Tx* tx, uint16_t frequency, uint32_t now) {
    if(tx->state == FmStarting || tx->state == FmOn || tx->reset_owned) return false;
    const uint8_t mode = tx->mode;
    memset(tx, 0, sizeof(*tx));
    if(!si4713_tx_mode_allows(mode)) {
        tx->state = FmFault;
        tx->error = FmErrLocked;
        return false;
    }
    if(!si4713_tx_valid_frequency(frequency)) {
        tx->state = FmFault;
        tx->error = FmErrFrequency;
        return false;
    }
    tx->frequency = frequency;
    tx->mode = tx->session_mode = mode;
    tx->target_power = si4713_tx_power_for_mode(mode);
    tx->state = FmStarting;
    tx->stage = ResetBegin;
    tx->start_at = tx->phase_at = tx->last_tick_at = now;
    return true;
}

static void advance(Si4713Tx* tx, uint8_t stage, uint32_t now) {
    tx->stage = stage;
    tx->phase = Send;
    tx->phase_at = now;
}

/* At most one write or one status read (+ one short response read) per tick.
 * AN332: tune and power commands require CTS and STC, with GET_INT_STATUS
 * used to obtain STC. Do not issue the next tuning command prematurely.
 * The caller owns the bus for this step only. */
static CommandResult command_step(
    Si4713Tx* tx, const uint8_t* cmd, size_t size, bool tune,
    uint8_t* response, size_t response_len) {
    uint8_t status = 0;
    switch(tx->phase) {
    case Send:
        if(!furi_hal_i2c_tx(bus, tx->address, cmd, size, IO_MS)) {
            tx->error = FmErrWrite;
            return Failed;
        }
        tx->phase = WaitCts;
        return Busy;
    case SendStc: {
        const uint8_t get_int = 0x14u;
        if(!furi_hal_i2c_tx(bus, tx->address, &get_int, 1, IO_MS)) {
            tx->error = FmErrWrite;
            return Failed;
        }
        tx->phase = WaitStc;
        return Busy;
    }
    case WaitCts:
    case WaitStc:
        if(!furi_hal_i2c_rx(bus, tx->address, &status, 1, IO_MS)) {
            tx->error = FmErrRead;
            return Failed;
        }
        if(status & ERR) {
            tx->error = FmErrChip;
            return Failed;
        }
        if(!(status & CTS)) return Busy;
        if(tx->phase == WaitStc) {
            if(status & STC) return Done;
            tx->phase = SendStc;
            return Busy;
        }
        if(tune) {
            tx->phase = SendStc;
            return Busy;
        }
        if(response_len) {
            if(!furi_hal_i2c_rx(bus, tx->address, response, response_len, IO_MS)) {
                tx->error = FmErrRead;
                return Failed;
            }
            if((response[0] & (CTS | ERR)) != CTS) {
                tx->error = FmErrChip;
                return Failed;
            }
        }
        return Done;
    default:
        tx->error = FmErrChip;
        return Failed;
    }
}

static bool status_matches(Si4713Tx* tx, const uint8_t* r, uint8_t power) {
    const uint16_t frequency = ((uint16_t)r[2] << 8) | r[3];
    if(frequency == tx->frequency && r[5] == power) return true;
    tx->fault_readback = true;
    tx->fault_frequency = frequency;
    tx->fault_expected_power = power;
    tx->fault_reported_power = r[5];
    return false;
}

/* All RF enable paths pass a confirmed Si4713 ID, a tune completion and
 * a frequency / power-off readback. The output setting is latched at
 * session start: minimum for normal/emergency, rated maximum only for
 * the explicitly selected controlled bench mode. Neither is a physical
 * radiated-field-strength or distance guarantee. */
void si4713_tx_tick(Si4713Tx* tx, uint32_t now) {
    if(tx->state != FmStarting && tx->state != FmOn) return;
    if(!si4713_tx_mode_allows(tx->mode) || tx->mode != tx->session_mode ||
       tx->target_power != si4713_tx_power_for_mode(tx->mode)) {
        fail(tx, FmErrLocked);
        return;
    }
    /* If the dispatcher was stalled, reset as soon as control returns.
     * This cannot shut down hardware during a processor freeze. */
    if(elapsed(now, tx->last_tick_at, DRIVER_GAP_MS)) {
        fail(tx, FmErrTimeout);
        return;
    }
    tx->last_tick_at = now;
    /* All transmitting modes continue while monitored and manually selected.
     * Startup, command and control-gap fault deadlines remain active. */
    if(tx->state == FmStarting && elapsed(now, tx->start_at, START_LIMIT_MS)) {
        fail(tx, FmErrTimeout);
        return;
    }
    if(tx->stage == ActiveWait) {
        if(elapsed(now, tx->phase_at, 1000u)) advance(tx, Monitor, now);
        else return;
    }
    if(elapsed(now, tx->phase_at, STAGE_LIMIT_MS)) {
        fail(tx, FmErrTimeout);
        return;
    }

    if(tx->stage == ResetBegin) {
        furi_hal_gpio_write(&gpio_ext_pc3, false);
        furi_hal_gpio_init(&gpio_ext_pc3, GpioModeOutputPushPull, GpioPullNo, GpioSpeedLow);
        tx->reset_owned = true;
        advance(tx, ResetRelease, now);
        return;
    }
    if(tx->stage == ResetRelease && !elapsed(now, tx->phase_at, 10u)) return;
    if(tx->stage == Address && !elapsed(now, tx->phase_at, 20u)) return;
    if(tx->stage == Oscillator) {
        if(elapsed(now, tx->phase_at, 500u)) advance(tx, RfOff, now);
        return;
    }

    static const uint8_t identify[] = {0x01u, 0x0fu, 0x50u};
    static const uint8_t boot[] = {0x01u, 0x12u, 0x50u}; /* XTAL, analogue stereo */
    static const uint8_t power_off[] = {0x31u, 0u, 0u, 0u, 0u};
    /* 45 kHz audio deviation, leaving room for default stereo pilot.
       The board and radiated output must still be tested for compliance. */
    static const uint8_t stereo[] = {0x12u, 0u, 0x21u, 0x00u, 0u, 3u};
    static const uint8_t unmute[] = {0x12u, 0u, 0x21u, 0x05u, 0u, 0u};
    static const uint8_t preemphasis[] = {0x12u, 0u, 0x21u, 0x06u, 0u, 0u};
    static const uint8_t audio_dev[] = {0x12u, 0u, 0x21u, 0x01u, 0x11u, 0x94u};
    const uint8_t power_on[] = {0x31u, 0u, 0u, tx->target_power, 0u};
    static const uint8_t read_status[] = {0x33u, 0x01u};
    static const uint8_t read_audio[] = {0x34u, 0x01u};
    const uint8_t tune[] = {0x30u, 0u, (uint8_t)(tx->frequency >> 8), (uint8_t)tx->frequency};
    uint8_t response[8] = {0};
    CommandResult r = Busy;

    furi_hal_i2c_acquire(bus);
    switch(tx->stage) {
    case ResetRelease:
        if(!furi_hal_gpio_read(&gpio_ext_pc0) || !furi_hal_gpio_read(&gpio_ext_pc1)) {
            tx->error = FmErrBus; r = Failed; break;
        }
        furi_hal_gpio_write(&gpio_ext_pc3, true);
        advance(tx, Address, now);
        break;
    case Address:
        if(furi_hal_i2c_is_device_ready(bus, 0xc6u, IO_MS)) tx->address = 0xc6u;
        else if(furi_hal_i2c_is_device_ready(bus, 0x22u, IO_MS)) tx->address = 0x22u;
        else {tx->error = FmErrAddress; r = Failed; break;}
        advance(tx, Identify, now);
        break;
    case Identify:
        r = command_step(tx, identify, sizeof(identify), false, response, sizeof(response));
        if(r == Done) {
            if(response[1] != 0x0du) {tx->error = FmErrPart; r = Failed;}
            else advance(tx, Boot, now);
        }
        break;
    case Boot:
        r = command_step(tx, boot, sizeof(boot), false, NULL, 0);
        if(r == Done) advance(tx, Oscillator, now);
        break;
    case RfOff:
        r = command_step(tx, power_off, sizeof(power_off), true, NULL, 0);
        if(r == Done) advance(tx, Stereo, now);
        break;
    case Stereo:
        r = command_step(tx, stereo, sizeof(stereo), false, NULL, 0);
        if(r == Done) advance(tx, AudioDeviation, now);
        break;
    case AudioDeviation:
        r = command_step(tx, audio_dev, sizeof(audio_dev), false, NULL, 0);
        if(r == Done) advance(tx, Unmute, now);
        break;
    case Unmute:
        r = command_step(tx, unmute, sizeof(unmute), false, NULL, 0);
        if(r == Done) advance(tx, Preemphasis, now);
        break;
    case Preemphasis:
        r = command_step(tx, preemphasis, sizeof(preemphasis), false, NULL, 0);
        if(r == Done) advance(tx, Tune, now);
        break;
    case Tune:
        r = command_step(tx, tune, sizeof(tune), true, NULL, 0);
        if(r == Done) advance(tx, VerifyOff, now);
        break;
    case VerifyOff:
        r = command_step(tx, read_status, sizeof(read_status), false, response, sizeof(response));
        if(r == Done) {
            if(!status_matches(tx, response, 0)) {tx->error = FmErrVerify; r = Failed;}
            else advance(tx, Enable, now);
        }
        break;
    case Enable:
        r = command_step(tx, power_on, sizeof(power_on), true, NULL, 0);
        if(r == Done) advance(tx, VerifyOn, now);
        break;
    case VerifyOn:
    case Monitor:
        r = command_step(tx, read_status, sizeof(read_status), false, response, sizeof(response));
        if(r == Done) {
            if(!status_matches(tx, response, tx->target_power)) {tx->error = FmErrVerify; r = Failed;}
            else {
                tx->reported_power = response[5];
                tx->antenna_cap = response[6];
                tx->state = FmOn;
                advance(tx, AudioMonitor, now);
            }
        }
        break;
    case AudioMonitor:
        /* AN332 TX_ASQ_STATUS: STATUS + RESP1..4, level signed dBFS.
         * INTACK clears the interval's flags for the next sample. */
        r = command_step(tx, read_audio, sizeof(read_audio), false, response, 5);
        if(r == Done) {
            tx->audio_flags = response[1] & 7u;
            tx->audio_level = (int8_t)((int)response[4] - ((response[4] & 0x80u) ? 256 : 0));
            tx->audio_valid = true;
            advance(tx, ActiveWait, now);
        }
        break;
    default: tx->error = FmErrChip; r = Failed; break;
    }
    furi_hal_i2c_release(bus);
    if(r == Failed) fail(tx, (FmError)tx->error);
}

