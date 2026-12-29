/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

/* One-slot, dispatcher-owned FM mailbox, independent of menu actions.
 * Navigation is intentionally coalesced; a lock/stop always wins. */
typedef enum {
    FmActionNone = 0,
    FmActionLeft,
    FmActionRight,
    FmActionOk,
    FmActionMode,
    FmActionLock,
} FmAction;

static inline uint8_t fm_action_push(uint8_t pending, FmAction incoming, bool active) {
    if(pending == FmActionLock) return FmActionLock;
    if(incoming == FmActionLock ||
       (active && (incoming == FmActionOk || incoming == FmActionMode))) {
        return FmActionLock;
    }
    if(incoming >= FmActionLeft && incoming <= FmActionMode) return (uint8_t)incoming;
    return pending;
}

static inline FmAction fm_action_take(uint8_t* pending) {
    const uint8_t value = *pending;
    *pending = FmActionNone;
    return value >= FmActionLeft && value <= FmActionLock
        ? (FmAction)value : FmActionNone;
}
