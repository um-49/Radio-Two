/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#pragma once
#include <gui/view.h>
#include <gui/view_stack.h>

typedef enum {RtMarkPineapple,RtMarkKey,RtMarkLock} RtCornerMark;

/* Fixed 7x7, transparent marks. No framebuffer or timer. */
void rt_corner_draw(Canvas* canvas,RtCornerMark mark);

typedef struct {
    ViewStack* stack;
    View* overlay;
    View* base;
} RtMarkedMenu;

/* Borrow the existing submenu view. Only the returned root is registered. */
View* rt_marked_menu_init(RtMarkedMenu* menu,View* base,RtCornerMark mark);
void rt_marked_menu_free(RtMarkedMenu* menu);
