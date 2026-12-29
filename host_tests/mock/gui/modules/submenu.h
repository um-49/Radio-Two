/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#pragma once
#include "../view_dispatcher.h"
#include <string.h>
typedef struct {View* v;char header[64];unsigned n;void(*cb[16])(void*,uint32_t);void* context[16];uint32_t id[16];} Submenu;
static inline Submenu* submenu_alloc(void){Submenu* s=calloc(1,sizeof(*s));s->v=view_alloc();s->v->context=s;return s;}
static inline void submenu_free(Submenu* s){view_free(s->v);free(s);}
static inline View* submenu_get_view(Submenu* s){return s->v;}
static inline void submenu_reset(Submenu* s){s->n=0;}
static inline void submenu_set_header(Submenu* s,const char* h){strncpy(s->header,h,sizeof(s->header)-1);}
static inline void submenu_add_item(Submenu* s,const char* label,uint32_t id,void(*cb)(void*,uint32_t),void* ctx){(void)label;s->id[s->n]=id;s->cb[s->n]=cb;s->context[s->n++]=ctx;}
