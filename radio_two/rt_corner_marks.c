/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#include "rt_corner_marks.h"
#include <stddef.h>

/* Each byte is one 7-pixel row, least-significant bit at the left. */
static const uint8_t marks[][7]={
    {0x1c,0x2a,0x36,0x2a,0x1c,0x2a,0x49}, /* upside-down pineapple */
    {0x0e,0x0a,0x0e,0x04,0x3c,0x24,0x04}, /* key */
    {0x1c,0x14,0x14,0x3e,0x2a,0x22,0x3e}, /* padlock */
};
void rt_corner_draw(Canvas* canvas,RtCornerMark mark){
    if((unsigned)mark>=sizeof(marks)/sizeof(marks[0]))return;
    /* Invert just the set pixels, so a highlighted menu row also works. */
    canvas_set_color(canvas,ColorXOR);
    for(unsigned y=0;y<7;y++)
        for(unsigned x=0;x<7;x++)
            if(marks[mark][y]&(1u<<x))canvas_draw_dot(canvas,1+x,57+y);
    canvas_set_color(canvas,ColorBlack);
}
static void pineapple(Canvas* canvas,void* model){(void)model;rt_corner_draw(canvas,RtMarkPineapple);}
static void key(Canvas* canvas,void* model){(void)model;rt_corner_draw(canvas,RtMarkKey);}
static void lock(Canvas* canvas,void* model){(void)model;rt_corner_draw(canvas,RtMarkLock);}
static bool pass_input(InputEvent* event,void* context){(void)event;(void)context;return false;}
View* rt_marked_menu_init(RtMarkedMenu* menu,View* base,RtCornerMark mark){
    menu->base=base;
    menu->stack=view_stack_alloc();
    menu->overlay=view_alloc();
    if(!menu->stack||!menu->overlay){
        if(menu->stack)view_stack_free(menu->stack);
        if(menu->overlay)view_free(menu->overlay);
        menu->stack=NULL;menu->overlay=NULL;
        return base;
    }
    view_set_draw_callback(menu->overlay,mark==RtMarkPineapple?pineapple:mark==RtMarkKey?key:lock);
    view_set_input_callback(menu->overlay,pass_input);
    view_stack_add_view(menu->stack,base);
    view_stack_add_view(menu->stack,menu->overlay);
    return view_stack_get_view(menu->stack);
}
void rt_marked_menu_free(RtMarkedMenu* menu){
    if(menu->stack){
        view_stack_remove_view(menu->stack,menu->overlay);
        view_stack_remove_view(menu->stack,menu->base);
        view_free(menu->overlay);
        view_stack_free(menu->stack);
    }
    menu->stack=NULL;menu->overlay=NULL;menu->base=NULL;
}
