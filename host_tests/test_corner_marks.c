/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "rt_corner_marks.h"
static unsigned input_count;
static bool base_input(InputEvent* e,void* ctx){(void)e;(void)ctx;input_count++;return true;}
static void base_draw(Canvas* c,void* model){(void)model;canvas_clear(c);canvas_set_color(c,ColorBlack);canvas_draw_dot(c,100,50);}
int main(void){
    Canvas c={0};unsigned counts[3]={0};
    for(unsigned mark=0;mark<3;mark++){
        memset(&c,0,sizeof(c));
        rt_corner_draw(&c,(RtCornerMark)mark);
        assert(c.color==ColorBlack);
        for(unsigned y=0;y<64;y++)
            for(unsigned x=0;x<128;x++)
                if(c.pixels[y][x]){assert(x>=1&&x<=7&&y>=57&&y<=63);counts[mark]++;}
        assert(counts[mark]>=15&&counts[mark]<=28&&counts[mark]==c.dots);
        rt_corner_draw(&c,(RtCornerMark)mark);
        for(unsigned y=0;y<64;y++)for(unsigned x=0;x<128;x++)assert(!c.pixels[y][x]);
    }
    assert(counts[0]!=counts[1]&&counts[1]!=counts[2]);
    rt_corner_draw(&c,(RtCornerMark)99);assert(c.dots==2*counts[2]);
    for(unsigned mark=0;mark<3;mark++){
        memset(&c,0,sizeof(c));
        RtMarkedMenu m={0};
        View* base=view_alloc();
        view_set_draw_callback(base,base_draw);view_set_input_callback(base,base_input);
        View* root=rt_marked_menu_init(&m,base,(RtCornerMark)mark);
        assert(root!=base&&m.stack->count==2);
        mock_stack_draw(m.stack,&c);
        assert(c.pixels[50][100]&&c.dots==1+counts[mark]);
        InputEvent e={.key=InputKeyOk,.type=InputTypeShort};
        assert(root->input(&e,root->context)&&input_count==mark+1);
        rt_marked_menu_free(&m);assert(!m.stack&&!m.overlay&&!m.base);
        assert(base->input(&e,base->context));input_count--;
        view_free(base);
    }
    puts("PASS three 7x7 corner marks, transparent XOR, menu draw order, input pass-through and cleanup");
}
