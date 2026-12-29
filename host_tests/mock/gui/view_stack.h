/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#pragma once
#include "view.h"
#include <assert.h>
typedef struct {
    View* root;
    View* child[2];
    unsigned count;
} ViewStack;
static inline bool mock_stack_input(InputEvent* e,void* context){
    ViewStack* s=context;
    for(unsigned i=s->count;i>0;i--){
        View* v=s->child[i-1];
        if(v->input&&v->input(e,v->context))return true;
    }
    return false;
}
static inline ViewStack* view_stack_alloc(void){
    ViewStack* s=calloc(1,sizeof(*s));s->root=view_alloc();
    s->root->context=s;s->root->input=mock_stack_input;return s;
}
static inline View* view_stack_get_view(ViewStack* s){return s->root;}
static inline void view_stack_add_view(ViewStack* s,View* v){assert(s->count<2);s->child[s->count++]=v;}
static inline void view_stack_remove_view(ViewStack* s,View* v){for(unsigned i=0;i<s->count;i++)if(s->child[i]==v){for(unsigned j=i;j+1<s->count;j++)s->child[j]=s->child[j+1];s->count--;return;}}
static inline void view_stack_free(ViewStack* s){assert(s->count==0);view_free(s->root);free(s);}
static inline void mock_stack_draw(ViewStack* s,Canvas* c){for(unsigned i=0;i<s->count;i++){View* v=s->child[i];if(v->draw)v->draw(c,v->model);}}
