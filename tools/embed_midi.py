# Copyright (C) 2026 TuringMindset
# SPDX-License-Identifier: GPL-3.0-only
# See LICENSE at the project root for terms and warranty disclaimer.
"""Convert the supplied evenly spaced monophonic MIDI sequence to C data.
Usage: python tools/embed_midi.py assets/MusicForApp.MID radio_two/rt_meter_melody.c
Rejects unsupported arrangements instead of guessing missing notes or tempo.
"""
from pathlib import Path
from fractions import Fraction
import struct
import sys

def vlq(s,p):
    v=0
    for _ in range(4):
        n=s[p];p+=1;v=(v<<7)|(n&127)
        if not n&128:return v,p
    raise ValueError("Invalid variable-length quantity")

def extract(path):
    d=Path(path).read_bytes()
    assert d[:4]==b'MThd'
    h,fmt,tracks,div=struct.unpack('>IHHH',d[4:14])
    assert fmt==0 and tracks==1 and 0<div<32768
    i=8+h
    assert d[i:i+4]==b'MTrk'
    n=int.from_bytes(d[i+4:i+8],'big')
    s=d[i+8:i+8+n];assert len(s)==n
    p=tick=0;last=None;notes=[];active={};tempo=500000;end=None
    while p<len(s):
        delta,p=vlq(s,p);tick+=delta;code=s[p];p+=1
        if code<128:
            assert last is not None
            p-=1;code=last
        if code==255:
            typ=s[p];p+=1;n,p=vlq(s,p);x=s[p:p+n];p+=n;last=None
            if typ==0x51:
                assert tick==0 and len(x)==3
                tempo=int.from_bytes(x,'big')
            elif typ==0x2f:
                assert n==0 and p==len(s)
                end=tick
        elif code in (0xf0,0xf7):
            n,p=vlq(s,p);p+=n;last=None
        else:
            last=code;cmd=code&240;ch=code&15
            n=1 if cmd in (0xc0,0xd0) else 2
            x=s[p:p+n];p+=n;assert len(x)==n
            if cmd==0x90 and x[1]:
                assert not active
                active[ch,x[0]]=tick
            elif cmd==0x80 or (cmd==0x90 and x[1]==0):
                notes.append((active.pop((ch,x[0])),tick,x[0]))
    assert end is not None and not active and len(notes)>1
    notes.sort()
    step=notes[1][0]-notes[0][0]
    gate=notes[0][1]-notes[0][0]
    assert step>gate>0 and 0<len(notes)<=255 and notes[0][0]==0
    assert all(a==j*step and b-a==gate for j,(a,b,_) in enumerate(notes))
    assert end==len(notes)*step
    step_ms=Fraction(step*tempo,div*1000);gate_ms=Fraction(gate*tempo,div*1000)
    assert step_ms.denominator==1 and 0<round(gate_ms)<step_ms
    return [pitch for _,_,pitch in notes],int(step_ms),round(gate_ms),tempo,gate_ms

def main(src,dst):
    notes,step,gate,tempo,exact=extract(src)
    unique=sorted(set(notes))
    freqs={n:440*2**((n-69)/12) for n in unique}
    # Original pitches and exact slot spacing from the user MIDI.
    rows=['    '+', '.join(map(str,notes[i:i+16]))+',' for i in range(0,len(notes),16)]
    head='/* Auto-generated from user-provided MusicForApp.MID. Do not hand edit. */\n#include "rt_meter_melody.h"\n'
    out='/* Copyright (C) 2026 TuringMindset\n * SPDX-License-Identifier: GPL-3.0-only\n * See LICENSE at the project root for terms and warranty disclaimer.\n */\n'+head+f'const uint16_t rt_meter_step_ms={step};\nconst uint16_t rt_meter_gate_ms={gate};\n'
    out+='static const uint8_t pitches[]={\n'+'\n'.join(rows)+'\n};\n'
    out+='const uint8_t rt_meter_note_count=sizeof(pitches)/sizeof(pitches[0]);\n'
    out+='uint8_t rt_meter_midi_note(uint8_t i){return i<rt_meter_note_count?pitches[i]:0;}\n'
    out+='float rt_meter_note_hz(uint8_t i){\n    switch(rt_meter_midi_note(i)){\n'
    out+=''.join(f'    case {n}:return {freqs[n]:.6f}f;\n' for n in unique)
    out+='    default:return 0.0f;\n    }\n}\n'
    Path(dst).write_text(out)
    print(f'{len(notes)} notes; tempo {60_000_000/tempo:g} bpm; step {step} ms; gate {exact} ms rounded to {gate} ms; loop {len(notes)*step} ms')

if __name__=='__main__':
    main(*sys.argv[1:])
