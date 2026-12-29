/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#include "rt_startup_settings.h"
#include <string.h>

RtStartupSettings rt_startup_settings_decode(const char* saved){
    RtStartupSettings defaults={true,true,false};
    if(!saved)return defaults;
    size_t n=strlen(saved);
    if(n!=2&&n!=3)return defaults;
    for(size_t i=0;i<n;i++){
        if(saved[i]!='0'&&saved[i]!='1')return defaults;
    }
    // The two-character 1.9 record is fully backward compatible.
    return (RtStartupSettings){saved[0]=='1',saved[1]=='1',n==3&&saved[2]=='1'};
}
void rt_startup_settings_encode(RtStartupSettings settings,char out[4]){
    out[0]=(char)('0'+settings.animation);
    out[1]=(char)('0'+settings.music);
    out[2]=(char)('0'+settings.quick_start);
    out[3]='\0';
}
RtStartupMode rt_startup_mode(RtStartupSettings settings){
    if(settings.quick_start)return RtStartupDashboard;
    return settings.animation?RtStartupIntro:RtStartupSplash;
}
