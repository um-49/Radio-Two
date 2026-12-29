/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "furi_hal.h"
#include "furi_hal_i2c_config.h"
#include "furi_hal_resources.h"
#include "si4713_tx.h"

const FuriHalI2cBusHandle furi_hal_i2c_handle_external={1};
const GpioPin gpio_ext_pc0={0},gpio_ext_pc1={1},gpio_ext_pc3={3};
enum Scenario { Normal, AltAddress, BusLow, NoAck, WrongPart, VerifyOffFreq, VerifyOffPower,
    VerifyOnPower, MonitorLost, EnableAmbiguous, MonitorMismatch, AudioLost, AudioError, StcNever, CtsNever, CommandError, WriteFailure, ReadFailure };
static enum Scenario scenario;
static bool locked, rst, analog=true, output, identified, booted, off_done, tuned, off_verified, on_verified;
static unsigned writes, enables, resets, phase_reads, tune_polls, monitor_polls, calls;
static unsigned fail_write_at, fail_read_at, reads, audio_polls, props;
static uint8_t cmd, command_mode, power, address, expected_power;
static uint16_t frequency;
static bool waiting_stc;
static uint32_t now;
static uint32_t first_enable_at, first_tune_at;

uint32_t furi_ms_to_ticks(uint32_t ms){return ms;}
void furi_delay_ms(uint32_t ms){assert(ms<=10);}
void furi_hal_gpio_write(const GpioPin* p,bool value){
    assert(p->id==3);
    if(value)assert(locked && !analog);
    rst=value;
    if(!value){output=false;power=0;waiting_stc=false;resets++; identified=booted=off_done=tuned=off_verified=on_verified=false;props=0;}
}
void furi_hal_gpio_init(const GpioPin* p,GpioMode m,GpioPull pull,GpioSpeed speed){
    assert(p->id==3 && pull==GpioPullNo && speed==GpioSpeedLow);
    analog=m==GpioModeAnalog;
    if(analog)assert(!rst&&!output);
}
bool furi_hal_gpio_read(const GpioPin* p){assert(locked && p->id!=3);return scenario!=BusLow;}
void furi_hal_i2c_acquire(const FuriHalI2cBusHandle* b){assert(b==&furi_hal_i2c_handle_external && !locked);locked=true;}
void furi_hal_i2c_release(const FuriHalI2cBusHandle* b){assert(b==&furi_hal_i2c_handle_external && locked);locked=false;}
bool furi_hal_i2c_is_device_ready(const FuriHalI2cBusHandle* b,uint8_t a,uint32_t t){
    assert(b==&furi_hal_i2c_handle_external && locked && rst && t==20);
    assert(a==0xc6 || a==0x22);
    if(scenario==NoAck)return false;
    address=scenario==AltAddress?0x22:0xc6;
    return a==address;
}
bool furi_hal_i2c_tx(const FuriHalI2cBusHandle* b,uint8_t a,const uint8_t* d,size_t n,uint32_t t){
    assert(b==&furi_hal_i2c_handle_external && locked && rst && a==address && t==20);
    writes++;
    if(scenario==WriteFailure && writes==fail_write_at)return false;
    cmd=d[0];phase_reads=0;
    if(cmd!=0x14) assert(!waiting_stc);
    switch(cmd){
    case 0x01:
        assert(n==3 && d[2]==0x50);
        command_mode=d[1];
        if(command_mode==0x0f)assert(!identified&&!booted&&!output);
        else {assert(command_mode==0x12&&identified&&!output);booted=true;}
        break;
    case 0x12:
        assert(booted && off_done && n==6 && d[1]==0 && d[2]==0x21 && !output);
        {static const uint8_t expected[4][3]={{0,0,3},{1,0x11,0x94},{5,0,0},{6,0,0}};
        assert(props<4 && !memcmp(d+3,expected[props],3)); props++;}
        break;
    case 0x30:
        assert(booted && off_done && !output && props==4 && n==4 && d[1]==0);
        first_tune_at=now;
        frequency=((uint16_t)d[2]<<8)|d[3];assert(si4713_tx_valid_frequency(frequency));
        waiting_stc=true;tune_polls=0;tuned=true;
        break;
    case 0x31:
        assert(booted && n==5 && d[1]==0 && d[2]==0 && d[4]==0);
        power=d[3];
        assert(power==0 || power==expected_power);
        if(power){
            assert(identified && tuned && off_verified && !output);
            output=true;enables++;first_enable_at=now;
            if(scenario==EnableAmbiguous)return false;
        }else{assert(!output);off_done=true;}
        waiting_stc=true;tune_polls=0;break;
    case 0x14: assert(waiting_stc&&n==1);tune_polls++;break;
    case 0x33: assert(tuned&&n==2&&d[1]==1); if(on_verified)monitor_polls++;break;
    case 0x34: assert(on_verified&&output&&n==2&&d[1]==1);audio_polls++;break;
    default: assert(!"Unexpected I2C command");
    }
    return true;
}
bool furi_hal_i2c_rx(const FuriHalI2cBusHandle* b,uint8_t a,uint8_t* d,size_t n,uint32_t t){
    assert(b==&furi_hal_i2c_handle_external && locked && rst && a==address && t==20);
    ++reads;
    if((scenario==ReadFailure && reads==fail_read_at) || (scenario==MonitorLost&&monitor_polls) || (scenario==AudioLost&&cmd==0x34))return false;
    if(n==1){
        phase_reads++;
        if(scenario==CtsNever){d[0]=0;return true;}
        if(scenario==CommandError||(scenario==AudioError&&cmd==0x34)){d[0]=0xc0;return true;}
        if(cmd==0x14){d[0]=0x80;if(tune_polls>=2 && scenario!=StcNever){d[0]|=1;waiting_stc=false;}}
        else d[0]=0x80;
        return true;
    }
    assert(phase_reads);
    memset(d,0,n);d[0]=0x80;
    if(cmd==0x34) {assert(n==5);d[1]=audio_polls==1?4:0;d[4]=audio_polls==1?0xe8:0xd0;return true;}
    assert(n==8);
    if(cmd==0x01){
        assert(command_mode==0x0f);d[1]=scenario==WrongPart?12:13;identified=d[1]==13;
    }else{
        assert(cmd==0x33);
        uint16_t f=frequency;
        if(!output&&scenario==VerifyOffFreq)f+=20;
        d[2]=f>>8;d[3]=f;d[5]=power;d[6]=output?73:0;
        if(!output&&scenario==VerifyOffPower)d[5]=88;
        if(output&&(scenario==VerifyOnPower||(scenario==MonitorMismatch&&monitor_polls)))d[5]=power==FM_TEST_LEVEL?FM_FULL_LEVEL:FM_TEST_LEVEL;
        if(!output && d[5]==0 && f==frequency)off_verified=true;
        if(output&&d[5]==expected_power)on_verified=true;
    }
    return true;
}
static void setup(enum Scenario s) {
    expected_power=FM_TEST_LEVEL;
    scenario=s;locked=rst=output=false;analog=true;identified=booted=off_done=tuned=off_verified=on_verified=false;
    writes=enables=resets=phase_reads=tune_polls=monitor_polls=calls=reads=0;
    fail_write_at=fail_read_at=1; cmd=command_mode=power=address=0;frequency=0;waiting_stc=false;now=10;first_enable_at=first_tune_at=0;audio_polls=props=0;
}
static void tick(Si4713Tx* x) {
    si4713_tx_tick(x,now);
    assert(!locked);
    if(x->state==FmOff||x->state==FmFault)assert(!output&&!rst&&analog&&!x->reset_owned);
    if(x->state==FmOn)assert(output&&on_verified&&enables>0);
    now+=50;calls++;
    assert(calls<100000);
}
static void reach_terminal_or_on(Si4713Tx* x){
    while(x->state==FmStarting)tick(x);
}
static void verify_stopped(Si4713Tx* x) {
    si4713_tx_stop(x);
    assert(x->mode==FmModeLocked && x->session_mode==FmModeLocked && x->state==FmOff && !locked && analog && !rst && !output && !x->audio_valid && x->reported_power==0 && x->target_power==0);
    unsigned before=resets;
    si4713_tx_stop(x);assert(resets==before);
}
static bool begin_test(Si4713Tx* x,uint16_t frequency,uint32_t time) {
    si4713_tx_select_mode(x,FmModeTest);
    return si4713_tx_begin(x,frequency,time);
}
static bool begin_full(Si4713Tx* x,uint16_t frequency,uint32_t time) {
    expected_power=115u; /* independent expected chip setting */
    si4713_tx_select_mode(x,FmModeFullRange);
    assert(x->state==FmOff && !output);
    return si4713_tx_begin(x,frequency,time);
}
static void fail_case(enum Scenario s,FmError e,bool allow_enable){
    setup(s);Si4713Tx x={0};assert(begin_test(&x,8810,now));
    reach_terminal_or_on(&x);
    if(s==MonitorLost || s==MonitorMismatch || s==AudioLost || s==AudioError)while(x.state==FmOn)tick(&x);
    assert(x.mode==FmModeLocked && x.state==FmFault && x.error==e && !output && !rst && analog);
    if(!allow_enable)assert(enables==0);
    verify_stopped(&x);
}
int main(void){
    assert(!si4713_tx_valid_frequency(8800));assert(!si4713_tx_valid_frequency(10810));
    assert(!si4713_tx_valid_frequency(8820));assert(si4713_tx_valid_frequency(8810));
    assert(si4713_tx_valid_frequency(10790));
    for(unsigned a=0;a<2;a++){
        setup(a?AltAddress:Normal);Si4713Tx x={0};assert(begin_test(&x,10790,now));
        assert(!si4713_tx_begin(&x,8810,now));
        reach_terminal_or_on(&x);
        assert(x.state==FmOn && frequency==10790 && enables==1 && output);
        assert(x.mode==FmModeTest && x.session_mode==FmModeTest);
        assert(x.reported_power==FM_TEST_LEVEL && x.antenna_cap==73 && !x.audio_valid);
        while(x.state==FmOn && !x.audio_valid)tick(&x);
        assert(x.audio_valid && x.audio_level==-24 && x.audio_flags==4);
        while(x.state==FmOn && x.audio_flags==4)tick(&x);
        assert(x.audio_level==-48 && x.audio_flags==0);
        while(now-first_tune_at<60000u && x.state==FmOn)tick(&x);
        assert(x.state==FmOn && x.mode==FmModeTest && output && enables==1 &&
               now-first_tune_at>=60000u && monitor_polls>0 &&
               audio_polls>1 && x.audio_valid && first_enable_at>first_tune_at);
        verify_stopped(&x);
    }
    puts("PASS both addresses, stereo configuration, RF readback, signed audio level, overmodulation, continuous normal mode");
    fail_case(BusLow,FmErrBus,false);fail_case(NoAck,FmErrAddress,false);
    fail_case(WrongPart,FmErrPart,false);fail_case(VerifyOffFreq,FmErrVerify,false);
    fail_case(VerifyOffPower,FmErrVerify,false);fail_case(VerifyOnPower,FmErrVerify,true);
    fail_case(AudioLost,FmErrRead,true);fail_case(AudioError,FmErrChip,true);fail_case(MonitorLost,FmErrRead,true);fail_case(MonitorMismatch,FmErrVerify,true);fail_case(EnableAmbiguous,FmErrWrite,true);fail_case(StcNever,FmErrTimeout,false);
    fail_case(CtsNever,FmErrTimeout,false);fail_case(CommandError,FmErrChip,false);
    fail_case(WriteFailure,FmErrWrite,false);fail_case(ReadFailure,FmErrRead,false);
    puts("PASS bus, ID, command, timeout, RF/audio readback, and active-loss faults");
    /* Interrupt at every tick from reset to confirmed output. */
    setup(Normal);Si4713Tx baseline={0};assert(begin_test(&baseline,8810,now));
    reach_terminal_or_on(&baseline);unsigned startup_steps=calls; verify_stopped(&baseline);
    for(unsigned stop_at=0;stop_at<=startup_steps;stop_at++){
        setup(Normal);Si4713Tx x={0};assert(begin_test(&x,8810,now));
        for(unsigned j=0;j<stop_at;j++)tick(&x);
        verify_stopped(&x);unsigned old=enables;
        for(unsigned j=0;j<3;j++)tick(&x);
        assert(enables==old&&!output&&!x.audio_valid);
        assert(begin_test(&x,8810,now));
        reach_terminal_or_on(&x);assert(x.state==FmOn);
        verify_stopped(&x);
    }
    printf("PASS cancellation and restart at all %u startup tick boundaries\n",startup_steps+1);
    /* Every I2C write/read in the startup is separately failed. This includes
       the RF-enable write, power tune STC and post-enable readback. */
    setup(Normal);Si4713Tx x={0};assert(begin_test(&x,8810,now));reach_terminal_or_on(&x);
    unsigned max_writes=writes,max_reads=reads; verify_stopped(&x);
    for(unsigned i=1;i<=max_writes;i++){
        setup(WriteFailure);fail_write_at=i;Si4713Tx z={0};assert(begin_test(&z,8810,now));reach_terminal_or_on(&z);
        assert(z.state==FmFault&&z.error==FmErrWrite);verify_stopped(&z);
    }
    for(unsigned i=1;i<=max_reads;i++){
        setup(ReadFailure);fail_read_at=i;Si4713Tx z={0};assert(begin_test(&z,8810,now));reach_terminal_or_on(&z);
        assert(z.state==FmFault&&z.error==FmErrRead);verify_stopped(&z);
    }
    printf("PASS injected faults at every startup write (%u) and read (%u)\n",max_writes,max_reads);
    setup(Normal);now=UINT32_MAX-1000u;Si4713Tx wrap={0};assert(begin_test(&wrap,8810,now));
    reach_terminal_or_on(&wrap);assert(wrap.state==FmOn);
    while(now-first_tune_at<60000u && wrap.state==FmOn)tick(&wrap);
    assert(wrap.state==FmOn && output);verify_stopped(&wrap);
    setup(Normal);now=UINT32_MAX-1000u;Si4713Tx timed_wrap={0};
    si4713_tx_select_mode(&timed_wrap,FmModeEmergency);
    assert(si4713_tx_begin(&timed_wrap,8810,now));
    reach_terminal_or_on(&timed_wrap);assert(timed_wrap.state==FmOn);
    while(now-first_tune_at<60000u && timed_wrap.state==FmOn)tick(&timed_wrap);
    assert(timed_wrap.state==FmOn && output);verify_stopped(&timed_wrap);
    puts("PASS normal and emergency continuous session tick wraparound");
    setup(Normal);Si4713Tx bad={0};assert(!begin_test(&bad,8820,now));assert(bad.state==FmFault&&bad.error==FmErrFrequency);
    tick(&bad);assert(writes==0&&!output);verify_stopped(&bad);
    puts("PASS invalid frequency and idempotent stop");
    setup(Normal);Si4713Tx policy={0};
    assert(policy.mode==FmModeLocked);
    assert(!si4713_tx_begin(&policy,8810,now));
    assert(policy.state==FmFault && policy.error==FmErrLocked);
    for(unsigned i=0;i<10;i++)tick(&policy);
    assert(!writes&&!reads&&!resets&&!output&&!rst);
    si4713_tx_select_mode(&policy,255);
    assert(policy.mode==FmModeLocked);
    assert(!si4713_tx_begin(&policy,8810,now));
    assert(!writes&&!reads&&!resets);
    si4713_tx_select_mode(&policy,FmModeTest);
    assert(policy.mode==FmModeTest && !writes&&!reads&&!resets);
    assert(si4713_tx_begin(&policy,8810,now));
    reach_terminal_or_on(&policy);
    assert(policy.state==FmOn && output);
    unsigned old_writes=writes, old_enables=enables;
    si4713_tx_select_mode(&policy,FmModeEmergency);
    assert(policy.state==FmOff && policy.mode==FmModeEmergency && !output && !rst);
    for(unsigned i=0;i<10;i++)tick(&policy);
    assert(writes==old_writes && enables==old_enables && !output);
    assert(si4713_tx_begin(&policy,10790,now));
    reach_terminal_or_on(&policy);
    assert(policy.state==FmOn && policy.mode==FmModeEmergency && output && power==FM_TEST_LEVEL);
    while(now-first_tune_at<60000u && policy.state==FmOn)tick(&policy);
    assert(policy.state==FmOn && output && policy.mode==FmModeEmergency);
    verify_stopped(&policy);
    assert(!si4713_tx_begin(&policy,10790,now) && policy.error==FmErrLocked);
    verify_stopped(&policy);
    puts("PASS default lock, unknown mode, mode change stops RF, emergency continuous at same RF setting, manual stop relocks");
    /* Lock and policy change at every startup boundary, including after enable. */
    for(unsigned i=0;i<=startup_steps;i++){
        setup(Normal);Si4713Tx q={0};assert(begin_test(&q,8810,now));
        for(unsigned j=0;j<i;j++)tick(&q);
        si4713_tx_select_mode(&q,FmModeLocked);
        old_writes=writes;old_enables=enables;
        for(unsigned j=0;j<4;j++)tick(&q);
        assert(!output&&!rst && q.mode==FmModeLocked && q.state==FmOff);
        assert(!si4713_tx_begin(&q,8810,now));
        assert(writes==old_writes && enables==old_enables);
    }
    setup(Normal);Si4713Tx guard={0};assert(begin_test(&guard,8810,now));
    reach_terminal_or_on(&guard);assert(output);
    guard.mode=255;tick(&guard);
    assert(guard.state==FmFault && guard.error==FmErrLocked && !output && guard.mode==FmModeLocked);
    puts("PASS RF lock at all startup boundaries and invalid active policy fail-closed");

    assert(si4713_tx_power_for_mode(FmModeLocked)==0);
    assert(si4713_tx_power_for_mode(FmModeTest)==88);
    assert(si4713_tx_power_for_mode(FmModeEmergency)==88);
    assert(si4713_tx_power_for_mode(FmModeFullRange)==115);
    assert(si4713_tx_power_for_mode(255)==0);
    for(unsigned i=0;i<256;i++) assert(si4713_tx_next_normal_mode(i)!=FmModeFullRange);
    assert(si4713_tx_next_normal_mode(FmModeFullRange)==FmModeLocked);
    puts("PASS full range requires separate explicit mode; normal/emergency remain at 88 dBuV");

    for(unsigned a=0;a<2;a++){
        setup(a?AltAddress:Normal);Si4713Tx full={0};
        assert(begin_full(&full,10790,now));
        assert(full.target_power==115 && !output && writes==0);
        reach_terminal_or_on(&full);
        assert(full.state==FmOn && full.reported_power==115 && power==115 && enables==1);
        while(now-first_tune_at<60000u && full.state==FmOn)tick(&full);
        assert(full.state==FmOn && full.mode==FmModeFullRange && output &&
            now-first_tune_at>=60000u && monitor_polls>0);
        verify_stopped(&full);
    }
    puts("PASS max rated output in continuous bench mode at both addresses, active monitoring and manual stop");

    for(unsigned i=0;i<=startup_steps;i++){
        setup(Normal);Si4713Tx full={0};assert(begin_full(&full,8810,now));
        for(unsigned j=0;j<i;j++)tick(&full);
        si4713_tx_select_mode(&full,FmModeLocked);
        assert(!output && !rst && full.mode==FmModeLocked);
        unsigned old=enables;
        for(unsigned j=0;j<4;j++)tick(&full);
        assert(enables==old && !output);
        assert(!si4713_tx_begin(&full,8810,now));
    }
    printf("PASS bench-mode lock at all %u startup boundaries\n",startup_steps+1);
    for(unsigned i=1;i<=max_writes;i++){
        setup(WriteFailure);fail_write_at=i;Si4713Tx full={0};assert(begin_full(&full,8810,now));
        reach_terminal_or_on(&full);
        assert(full.state==FmFault&&full.error==FmErrWrite);
        verify_stopped(&full);
    }
    for(unsigned i=1;i<=max_reads;i++){
        setup(ReadFailure);fail_read_at=i;Si4713Tx full={0};assert(begin_full(&full,8810,now));
        reach_terminal_or_on(&full);
        assert(full.state==FmFault&&full.error==FmErrRead);
        verify_stopped(&full);
    }
    printf("PASS bench-mode injected faults at every startup write (%u) and read (%u)\n",max_writes,max_reads);
    const enum Scenario faults[]={VerifyOnPower,MonitorMismatch,MonitorLost,AudioLost,AudioError,EnableAmbiguous};
    const FmError errors[]={FmErrVerify,FmErrVerify,FmErrRead,FmErrRead,FmErrChip,FmErrWrite};
    for(unsigned i=0;i<sizeof(faults)/sizeof(faults[0]);i++){
        setup(faults[i]);Si4713Tx full={0};assert(begin_full(&full,8810,now));reach_terminal_or_on(&full);
        while(full.state==FmOn)tick(&full);
        assert(full.state==FmFault && full.error==errors[i] && full.mode==FmModeLocked);
        assert(full.fault_mode==FmModeFullRange);
        if(errors[i]==FmErrVerify) {
            assert(full.fault_readback && full.fault_frequency==8810);
            assert(full.fault_expected_power==115 && full.fault_reported_power==88);
        } else assert(!full.fault_readback);
        verify_stopped(&full);
        assert(!full.fault_readback && full.fault_mode==FmModeLocked);
    }
    setup(Normal);Si4713Tx full={0};assert(begin_full(&full,8810,now));reach_terminal_or_on(&full);
    full.mode=FmModeTest;tick(&full);
    assert(full.state==FmFault && full.error==FmErrLocked && !output);
    setup(Normal);Si4713Tx low={0};assert(begin_test(&low,8810,now));reach_terminal_or_on(&low);
    low.target_power=115;tick(&low);
    assert(low.state==FmFault && low.error==FmErrLocked && !output);
    setup(Normal);Si4713Tx swap={0};assert(begin_full(&swap,8810,now));reach_terminal_or_on(&swap);
    si4713_tx_select_mode(&swap,FmModeTest);assert(!output && swap.mode==FmModeTest);
    expected_power=88;assert(si4713_tx_begin(&swap,8810,now));reach_terminal_or_on(&swap);
    assert(swap.state==FmOn && power==88);verify_stopped(&swap);
    puts("PASS max-power readback and active-loss faults, latched power guard, and no carryover to normal mode");
    puts("PASS fault diagnostics retain full-range requested mode and actual power after safe reset");

    /* One hour per profile, tick-by-tick, twice: manual stop and late fault.
       No duration limit, repeated checks and exactly one RF enable. */
    const FmMode modes[]={FmModeTest,FmModeEmergency,FmModeFullRange};
    for(unsigned m=0;m<sizeof(modes)/sizeof(modes[0]);m++){
        for(unsigned fail_late=0;fail_late<2;fail_late++){
            setup(Normal);Si4713Tx prolonged={0};
            expected_power=modes[m]==FmModeFullRange?115:88;
            si4713_tx_select_mode(&prolonged,modes[m]);
            assert(si4713_tx_begin(&prolonged,8810,now));
            reach_terminal_or_on(&prolonged);
            assert(prolonged.state==FmOn && prolonged.session_mode==modes[m]);
            while(now-first_tune_at<3600000u && prolonged.state==FmOn)tick(&prolonged);
            assert(prolonged.state==FmOn && enables==1 && power==expected_power &&
                   monitor_polls>2000 && audio_polls>2000 && output);
            if(fail_late){
                scenario=MonitorLost;
                while(prolonged.state==FmOn)tick(&prolonged);
                assert(prolonged.state==FmFault && prolonged.error==FmErrRead && !output);
            }
            verify_stopped(&prolonged);
            unsigned previous_writes=writes;
            for(unsigned i=0;i<20;i++)tick(&prolonged);
            assert(!output && writes==previous_writes);
        }
    }
    puts("PASS six one-hour simulated sessions (all three modes): manual stop and late I2C loss");

    setup(Normal);Si4713Tx stalled={0};assert(begin_test(&stalled,8810,now));reach_terminal_or_on(&stalled);
    now+=3000;tick(&stalled);
    assert(stalled.state==FmFault && stalled.error==FmErrTimeout && !output);
    verify_stopped(&stalled);
    setup(Normal);Si4713Tx timed_guard={0};
    si4713_tx_select_mode(&timed_guard,FmModeEmergency);
    assert(si4713_tx_begin(&timed_guard,8810,now));reach_terminal_or_on(&timed_guard);
    timed_guard.mode=FmModeTest;tick(&timed_guard);
    assert(timed_guard.state==FmFault && timed_guard.error==FmErrLocked && !output);
    verify_stopped(&timed_guard);
    puts("PASS resumed dispatcher gap and active same-power policy mutation reset");
}
