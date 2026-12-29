/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#include "si4713_probe.h"
#include <furi.h>
#include <furi_hal.h>
#include <furi_hal_i2c.h>
#include <furi_hal_i2c_config.h>
#include <furi_hal_resources.h>

#define SI_I2C_TIMEOUT_MS 20u
#define SI_CTS_TRIES 25u
#define SI_CTS_DELAY_MS 10u
#define SI_CTS 0x80u
#define SI_ERR 0x40u

/* Silicon Labs AN332, FM transmitter POWER_UP, FUNC=15.
 * Query library ID only (no transmitter boot, tune or output enable).
 * Response: status, part, FW major/minor, reserved x2, chip rev, library ID.
 * The chip returns to power-down after the response.
 * Flipper HAL takes the shifted (8-bit) address. */
Si4713ProbeResult si4713_probe(void) {
    static const uint8_t addresses[] = {0x63u, 0x11u};
    static const uint8_t identify[] = {0x01u, 0x0fu, 0x50u};
    const FuriHalI2cBusHandle* bus = &furi_hal_i2c_handle_external;
    Si4713ProbeResult result = {.code = Si4713ProbeNoAck};
    uint8_t reply[8] = {0};
    uint8_t addr = 0;

    /* PC3 (header 7) is assigned exclusively to reset for this test.
     * Establish I2C idle first; reset needs SCL high at its rising edge. */
    furi_hal_i2c_acquire(bus);
    furi_hal_gpio_write(&gpio_ext_pc3, false);
    furi_hal_gpio_init(&gpio_ext_pc3, GpioModeOutputPushPull, GpioPullNo, GpioSpeedLow);
    furi_delay_ms(10);
    if(!furi_hal_gpio_read(&gpio_ext_pc0) || !furi_hal_gpio_read(&gpio_ext_pc1)) {
        result.code = Si4713ProbeBusLow;
        goto cleanup;
    }
    furi_hal_gpio_write(&gpio_ext_pc3, true);
    furi_delay_ms(20);

    for(unsigned i = 0; i < sizeof(addresses); ++i) {
        const uint8_t candidate = (uint8_t)(addresses[i] << 1);
        if(furi_hal_i2c_is_device_ready(bus, candidate, SI_I2C_TIMEOUT_MS)) {
            addr = candidate;
            result.address = addresses[i];
            break;
        }
    }
    if(!addr) goto cleanup;

    if(!furi_hal_i2c_tx(bus, addr, identify, sizeof(identify), SI_I2C_TIMEOUT_MS)) {
        result.code = Si4713ProbeWriteFailed;
        goto cleanup;
    }

    result.code = Si4713ProbeTimeout;
    for(unsigned i = 0; i < SI_CTS_TRIES; ++i) {
        furi_delay_ms(SI_CTS_DELAY_MS);
        if(!furi_hal_i2c_rx(bus, addr, &result.status, 1, SI_I2C_TIMEOUT_MS)) {
            result.code = Si4713ProbeReadFailed;
            continue;
        }
        if(result.status & SI_ERR) {
            result.code = Si4713ProbeChipError;
            goto cleanup;
        }
        if(!(result.status & SI_CTS)) {
            result.code = Si4713ProbeTimeout;
            continue;
        }
        if(!furi_hal_i2c_rx(bus, addr, reply, sizeof(reply), SI_I2C_TIMEOUT_MS)) {
            result.code = Si4713ProbeReadFailed;
            goto cleanup;
        }
        result.status = reply[0];
        if(result.status & SI_ERR) {
            result.code = Si4713ProbeChipError;
            goto cleanup;
        }
        if(!(result.status & SI_CTS)) {
            result.code = Si4713ProbeTimeout;
            continue;
        }
        result.part = reply[1];
        result.firmware_major = reply[2];
        result.firmware_minor = reply[3];
        result.chip_revision = reply[6];
        result.library_id = reply[7];
        result.code = result.part == 0x0du ? Si4713ProbeOk : Si4713ProbeWrongPart;
        goto cleanup;
    }

cleanup:
    /* A hardware reset also returns the chip to power-down if I2C failed.
     * Always release the bus and restore PC3 to high impedance.
     * VIN stays powered; this does not physically remove module power. */
    furi_hal_gpio_write(&gpio_ext_pc3, false);
    furi_delay_ms(10);
    furi_hal_gpio_init(&gpio_ext_pc3, GpioModeAnalog, GpioPullNo, GpioSpeedLow);
    furi_hal_i2c_release(bus);
    return result;
}
