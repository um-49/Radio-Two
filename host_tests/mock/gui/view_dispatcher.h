/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <core/event_loop_timer.h>
typedef enum {ColorWhite,ColorBlack,ColorXOR} Color;
typedef struct Canvas { Color color; uint8_t pixels[64][128]; unsigned dots; } Canvas;
typedef enum {InputKeyUp,InputKeyDown,InputKeyRight,InputKeyLeft,InputKeyOk,InputKeyBack} InputKey;
typedef enum {InputTypeShort,InputTypeRepeat,InputTypePress,InputTypeLong} InputType;
typedef struct {InputKey key;InputType type;} InputEvent;
typedef struct View {
    void* model;void* context;void (*draw)(Canvas*,void*);bool (*input)(InputEvent*,void*);
    void (*exit)(void*);uint32_t (*previous)(void*);
} View;
typedef struct {View* views[32];uint32_t current;} ViewDispatcher;
enum {ViewModelTypeLocking,FontPrimary,FontSecondary,AlignRight,AlignBottom,AlignCenter};
static inline View* view_alloc(void){return calloc(1,sizeof(View));}
static inline void view_free(View* v){free(v->model);free(v);}
static inline void view_allocate_model(View* v,int type,size_t n){(void)type;v->model=calloc(1,n);}
#define with_view_model(v,decl,code,update) do {decl=(v)->model;code;(void)(update);}while(0)
static inline void view_set_context(View* v,void* c){v->context=c;}
static inline void view_set_draw_callback(View* v,void (*cb)(Canvas*,void*)){v->draw=cb;}
static inline void view_set_input_callback(View* v,bool (*cb)(InputEvent*,void*)){v->input=cb;}
static inline void view_set_exit_callback(View* v,void (*cb)(void*)){v->exit=cb;}
static inline void view_set_previous_callback(View* v,uint32_t (*cb)(void*)){v->previous=cb;}
static inline void view_dispatcher_add_view(ViewDispatcher* d,uint32_t id,View* v){d->views[id]=v;}
static inline void view_dispatcher_remove_view(ViewDispatcher* d,uint32_t id){d->views[id]=NULL;}
static inline void view_dispatcher_switch_to_view(ViewDispatcher* d,uint32_t id){if(d->current==id)return;View* v=d->views[d->current];if(v&&v->exit)v->exit(v->context);d->current=id;}
static inline void canvas_clear(Canvas* c){for(unsigned y=0;y<64;y++)for(unsigned x=0;x<128;x++)c->pixels[y][x]=0;}
static inline void canvas_set_color(Canvas* c,Color color){c->color=color;}
static inline void canvas_draw_dot(Canvas* c,int x,int y){if(x>=0&&x<128&&y>=0&&y<64){c->pixels[y][x]=c->color==ColorXOR?!c->pixels[y][x]:c->color==ColorBlack;c->dots++;}}
static inline void canvas_set_font(Canvas* c,int f){(void)c;(void)f;}
static inline void canvas_draw_str(Canvas* c,int x,int y,const char* s){(void)c;(void)x;(void)y;(void)s;}
static inline void canvas_draw_str_aligned(Canvas* c,int x,int y,int a,int b,const char* s){(void)c;(void)x;(void)y;(void)a;(void)b;(void)s;}
static inline void canvas_draw_line(Canvas* c,int x,int y,int xx,int yy){(void)c;(void)x;(void)y;(void)xx;(void)yy;}
static inline void canvas_draw_frame(Canvas* c,int x,int y,int w,int h){canvas_draw_line(c,x,y,w,h);}
static inline void canvas_draw_box(Canvas* c,int x,int y,int w,int h){canvas_draw_line(c,x,y,w,h);}

static inline unsigned canvas_string_width(Canvas* c,const char* s){(void)c;unsigned n=0;while(*s){n+=6;s++;}return n;}

static inline FuriEventLoop* view_dispatcher_get_event_loop(ViewDispatcher* d){(void)d;static FuriEventLoop e;return &e;}

static inline void canvas_draw_xbm(Canvas* c,int x,int y,size_t w,size_t h,const uint8_t* b){(void)c;(void)x;(void)y;(void)w;(void)h;(void)b;}
