/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#pragma once
#include <gui/view_dispatcher.h>
#include <storage/storage.h>
typedef struct RtIntro RtIntro;
/* Intro exists only during playback. NULL means assets unavailable or
   allocation failed. Caller stays on its current/splash view in that case. */
RtIntro* rt_intro_start(ViewDispatcher* vd,Storage* storage,uint32_t id,
                        void (*splash)(Canvas*),bool sound);
bool rt_intro_done(const RtIntro* intro);
bool rt_intro_skipped(const RtIntro* intro);
/* Caller must switch away from the intro view before freeing. */
void rt_intro_free(RtIntro* intro);
