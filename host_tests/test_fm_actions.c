/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#include <assert.h>
#include <stdio.h>
#include "fm_actions.h"

int main(void) {
    uint8_t p=FmActionNone;
    assert(fm_action_take(&p)==FmActionNone);
    p=fm_action_push(p,FmActionLeft,false);
    p=fm_action_push(p,FmActionRight,false);
    assert(fm_action_take(&p)==FmActionRight && p==FmActionNone);
    p=fm_action_push(p,FmActionOk,false);
    assert(fm_action_take(&p)==FmActionOk);
    p=fm_action_push(p,FmActionMode,false);
    assert(fm_action_take(&p)==FmActionMode);
    /* All pairs/triples of input actions: any stop latched within the
       batch survives all later inputs, whether already transmitting or not. */
    unsigned checked=0;
    for(unsigned active=0;active<=1;active++) {
        for(FmAction a=FmActionLeft;a<=FmActionLock;a++) {
            for(FmAction b=FmActionLeft;b<=FmActionLock;b++) {
                for(FmAction c=FmActionLeft;c<=FmActionLock;c++) {
                    p=FmActionNone;
                    bool stop=false;
                    FmAction events[]={a,b,c};
                    for(unsigned i=0;i<3;i++) {
                        FmAction k=events[i];
                        stop=stop || k==FmActionLock ||
                            (active && (k==FmActionOk || k==FmActionMode));
                        p=fm_action_push(p,k,active);
                        if(stop) assert(p==FmActionLock);
                    }
                    assert(fm_action_take(&p)==(stop?FmActionLock:c));
                    assert(p==FmActionNone);
                    checked++;
                }
            }
        }
    }
    p=99;assert(fm_action_take(&p)==FmActionNone && p==0);
    printf("PASS FM lock priority and isolation across %u input sequences\n",checked);
}
