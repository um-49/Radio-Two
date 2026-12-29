# Copyright (C) 2026 TuringMindset
# SPDX-License-Identifier: GPL-3.0-only
# See LICENSE at the project root for terms and warranty disclaimer.
"""Convert the original introduction MIDI to a timed single-speaker arpeggio.
The first 11.5 s are retained at native tempo; final fade is applied at runtime.
No synthetic or reconstructed music. Source is the user-provided MIDI.
"""
from pathlib import Path
from collections import defaultdict,deque
from fractions import Fraction
import sys,struct,math
from embed_midi import vlq

END_MS=11500
MIN_MIDI=45 # keep bass pitches audible on the small buzzer by octave-folding
def read_midi(path):
    d=Path(path).read_bytes()
    assert d[:4]==b'MThd'
    h,fmt,tr,ppqn=struct.unpack('>IHHH',d[4:14]);assert fmt==0 and tr==1 and 0<ppqn<32768
    at=8+h;assert d[at:at+4]==b'MTrk';n=int.from_bytes(d[at+4:at+8],'big');s=d[at+8:at+8+n];assert len(s)==n
    active=defaultdict(deque);notes=[];p=tick=0;last=None;tempo=500000;end=None
    while p<len(s):
        delta,p=vlq(s,p);tick+=delta;status=s[p];p+=1
        if status<128:assert last is not None;p-=1;status=last
        if status==255:
            typ=s[p];p+=1;n,p=vlq(s,p);x=s[p:p+n];p+=n;last=None
            if typ==81:assert tick==0 and len(x)==3;tempo=int.from_bytes(x,'big')
            elif typ==47:assert n==0 and p==len(s);end=tick
        elif status in (240,247):
            n,p=vlq(s,p);p+=n;last=None
        else:
            last=status;cmd=status&240;ch=status&15
            n=1 if cmd in (192,208) else 2;x=s[p:p+n];p+=n;assert len(x)==n
            if cmd==144 and x[1]:active[ch,x[0]].append((tick,x[1]))
            elif cmd==128 or (cmd==144 and not x[1]):
                st,v=active[ch,x[0]].popleft();notes.append((st,tick,x[0],v))
    assert end is not None and not any(active.values())
    ms=lambda t:round(Fraction(t*tempo,ppqn*1000))
    return [(ms(a),ms(b),pitch,v) for a,b,pitch,v in sorted(notes)],ms(end),tempo

def convert(notes):
    # Partition at every original note onset/release (rounded ms).
    changes=defaultdict(list)
    for i,(start,end,pitch,vel) in enumerate(notes):
        if start>=END_MS:continue
        end=min(end,END_MS)
        if end>start:
            changes[start].append((i,pitch,vel,True))
            changes[end].append((i,pitch,vel,False))
    points=sorted(set(changes)|{0,END_MS})
    active={};events=[];previous=None
    # Preserve the highest sounding pitch at each segment's beginning, then
    # alternate through the remaining pitches, bass up. Chord notes <=20 ms
    # per slot; if a short boundary segment cannot fit every pitch select as
    # many as fit in >=8 ms. Low octaves are folded up without changing pitch class.
    for a,b in zip(points,points[1:]):
        for i,p,v,on in changes[a]:
            if on:
                while p<MIN_MIDI:p+=12
                active[i]=(p,v)
            else:active.pop(i,None)
        distinct={}
        for p,v in active.values():distinct[p]=max(v,distinct.get(p,0))
        ordered=sorted(distinct)
        if ordered:ordered=[ordered[-1]]+ordered[:-1]
        length=b-a
        if not ordered:seq=[(a,0,0)]
        elif len(ordered)==1:seq=[(a,ordered[0],distinct[ordered[0]])]
        else:
            slots=max(1,min(length//8,max(len(ordered),math.ceil(length/20))))
            seq=[(a+j*length//slots,ordered[j%len(ordered)],distinct[ordered[j%len(ordered)]]) for j in range(slots)]
        for item in seq:
            if item[1:]!=previous:events.append(item);previous=item[1:]
    events.append((END_MS,0,0))
    assert all(a[0]<b[0] for a,b in zip(events,events[1:]))
    return events

def main():
    src=Path('assets/MusicForApp Introduction.MID')
    notes,end,tempo=read_midi(src)
    events=convert(notes)
    pitches=sorted({p for t,p,v in events if p})
    out=['/* Generated from the supplied introduction MIDI, not from the meter melody. */',
         '#include "rt_intro_assets.h"','const RtIntroNote rt_intro_notes[]={']
    out.extend(f'    {{{t},{p},{v}}},' for t,p,v in events)
    out+=['};','const uint16_t rt_intro_note_count=sizeof(rt_intro_notes)/sizeof(rt_intro_notes[0]);',
        'float rt_intro_note_hz(uint8_t midi){','    switch(midi){']
    out.extend(f'    case {p}:return {440*2**((p-69)/12):.6f}f;' for p in pitches)
    out+=['    default:return 0.0f;','    }','}','']
    Path('radio_two/rt_intro_music.c').write_text('/* Copyright (C) 2026 TuringMindset\n * SPDX-License-Identifier: GPL-3.0-only\n * See LICENSE at the project root for terms and warranty disclaimer.\n */\n'+'\n'.join(out))
    print('Source:',len(notes),'notes, duration',end,'ms, tempo',60000000/tempo,
          'Intro:',END_MS,'ms,',len(events),'speaker events,',len(pitches),'pitches')
if __name__=='__main__':main()
