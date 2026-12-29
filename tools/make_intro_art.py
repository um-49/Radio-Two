# Copyright (C) 2026 TuringMindset
# SPDX-License-Identifier: GPL-3.0-only
# See LICENSE at the project root for terms and warranty disclaimer.
"""Produce original, 128x64 monochrome cinematic frames and compact C data.
Original vector animation, using user photos as proportion and anatomy reference.
Drawn at 5x resolution and reduced to LCD pixels.
Usage: python tools/make_intro_art.py
Run from the release root. Preview GIF goes to assets/intro_preview.gif.
"""
from PIL import Image,ImageDraw,ImageFont
import math,struct
from pathlib import Path

S=5
W,H=128,64
DURATION=11500
ZOOM_START=9900
SPLASH=10800
def smooth(x):
    x=max(0,min(1,x));return x*x*(3-2*x)
def render(t):
    im=Image.new('L',(W*S,H*S),255)
    d=ImageDraw.Draw(im)
    def pts(seq):return [(round(x*S),round(y*S)) for x,y in seq]
    def line(seq,fill=0,width=.8):d.line(pts(seq),fill=fill,width=max(1,round(width*S)),joint='curve')
    def poly(seq,fill=255,outline=0,width=.8):
        p=pts(seq);d.polygon(p,fill=fill)
        if outline is not None:line(seq+[seq[0]],outline,width)
    def rect(box,fill=255,outline=0,width=.8,r=0):
        b=tuple(round(v*S) for v in box)
        if r:d.rounded_rectangle(b,round(r*S),fill=fill,outline=outline,width=max(1,round(width*S)))
        else:d.rectangle(b,fill=fill,outline=outline,width=max(1,round(width*S)))
    def ellipse(box,fill=255,outline=0,width=.7):
        d.ellipse(tuple(round(v*S) for v in box),fill=fill,outline=outline,width=max(1,round(width*S)))
    def text(x,y,s,size=3.8,fill=0):
        font=ImageFont.truetype("DejaVuSansCondensed-Bold.ttf",round(size*S))
        d.text((round(x*S),round(y*S)),s,font=font,fill=fill,anchor='lt')
    # Room and tabletop. Subtle perspective marks, keep the silhouettes clean.
    line([(0,47),(128,47)],width=.6)
    line([(0,50),(128,50)],width=.5)
    line([(0,62),(30,58)],width=.5);line([(104,62),(127,61)],width=.5)
    # Large 1970s portable receiver in the background.
    ellipse((6,39,87,48),0,None)
    poly([(15,13),(24,8),(79,8),(87,13),(87,39),(79,45),(15,45)],255,0,1)
    poly([(79,13),(87,10),(87,39),(79,45)],0,None)
    rect((12,12,80,44),255,0,1.2,2.7)
    # Carry handle and extending antenna.
    line([(20,12),(22,7),(47,7),(50,12)],width=1.25)
    line([(64,12),(79,0)],width=1.05);ellipse((78,-.7,80,1.1),0,None)
    rect((16,16,76,24),0,0,.5,1)
    rect((18,17.5,74,22.5),255,None)
    for x in range(21,74,4):line([(x,18),(x,19.6 if x%8 else 21)],width=.6)
    line([(48,18),(48,22)],width=1.2)
    # Grille: alternating clean cuts and a little surrounding bevel.
    rect((16,27,51,41),0,None,r=1)
    for j,y in enumerate(range(28,41,2)):
        for x in range(18+j%2,50,3):line([(x,y),(x+1.5,y)],255,.75)
    ellipse((57,26,71,40),255,0,.9);ellipse((59,28,69,38),0,None)
    line([(64,33),(67,29)],255,1.1)
    ellipse((73,27,77,31),255,0,.5);ellipse((73,35,77,39),0,None)
    text(16,13.3,"FM",2.4)
    # Device housing is redrawn from reference proportions. All coordinates
    # are in native screen space; rounded paths are sampled at high resolution.
    def bezier(start, *segments):
        """Straight and cubic path segments, sampled into a smooth contour."""
        out=[start];p=start
        for c in segments:
            if len(c)==2:
                out.append(c);p=c;continue
            a=(c[0],c[1]);b=(c[2],c[3]);e=(c[4],c[5])
            for i in range(1,17):
                u=i/16;v=1-u
                out.append((v**3*p[0]+3*v*v*u*a[0]+3*v*u*u*b[0]+u**3*e[0],
                            v**3*p[1]+3*v*v*u*a[1]+3*v*u*u*b[1]+u**3*e[1]))
            p=e
        return out
    pose=smooth((t-500)/3400)
    dx=90*(1-pose)
    dy=-29*(1-pose)-5.5
    if 3900<t<4400:dy-=.55*math.sin((t-3900)/500*math.pi)
    release=smooth((t-4100)/2300)
    # Lift and unfurl first. The open hand lingers visibly above the
    # stationary device, then travels up/right out of frame. Four fingers
    # have staggered lengths and separate joint trajectories.
    loosen=smooth((t-3650)/1050)
    opening=smooth((t-4170)/740)
    lifting=smooth((t-4100)/850)
    withdraw=smooth((t-5000)/1400)
    hand_dx=dx+lifting*2.7+withdraw*66
    hand_dy=dy-lifting*10.0-withdraw*13
    def tr(seq,xx,yy):return [(x+xx,y+yy) for x,y in seq]
    def hpath(seq,fill=255,outline=0,width=.72,ox=0,oy=0):
        poly(tr(seq,hand_dx+ox,hand_dy+oy),fill,outline,width)
    def hstroke(seq,fill=0,width=.57,ox=0,oy=0):
        line(tr(seq,hand_dx+ox,hand_dy+oy),fill,width)
    def route(seq,fill=255,outline=0,width=.8):poly(tr(seq,dx,dy),fill,outline,width)
    def rr(b,fill=255,outline=0,width=.8,r=0):
        rect((b[0]+dx,b[1]+dy,b[2]+dx,b[3]+dy),fill,outline,width,r)
    def ee(b,fill=255,outline=0,width=.7):
        ellipse((b[0]+dx,b[1]+dy,b[2]+dx,b[3]+dy),fill,outline,width)
    def ll(seq,fill=0,width=.8):line(tr(seq,dx,dy),fill,width)
    def finger_shape(joints,widths):
        # Catmull-Rom sampled path with tapered widths and circular cap.
        center=[];half=[]
        for i in range(len(joints)-1):
            p0=joints[max(i-1,0)];p1=joints[i];p2=joints[i+1]
            p3=joints[min(i+2,len(joints)-1)]
            for step in range(12):
                u=step/12;u2=u*u;u3=u2*u
                center.append(tuple(.5*((2*p1[k])+(-p0[k]+p2[k])*u+
                    (2*p0[k]-5*p1[k]+4*p2[k]-p3[k])*u2+
                    (-p0[k]+3*p1[k]-3*p2[k]+p3[k])*u3) for k in range(2)))
                half.append((widths[i]+(widths[i+1]-widths[i])*u)/2)
        center.append(joints[-1]);half.append(widths[-1]/2)
        sides=[[],[]];tangents=[]
        for i,(x,y) in enumerate(center):
            a=center[max(i-1,0)];b=center[min(i+1,len(center)-1)]
            vx=b[0]-a[0];vy=b[1]-a[1];norm=math.hypot(vx,vy) or 1.0
            vx/=norm;vy/=norm;tangents.append((vx,vy))
            n=(-vy,vx)
            for side,sign in enumerate((1,-1)):
                sides[side].append((x+sign*n[0]*half[i],y+sign*n[1]*half[i]))
        x,y=center[-1];vx,vy=tangents[-1];radius=half[-1]
        cap=[]
        for i in range(13):
            a=math.pi*i/12
            cap.append((x+radius*(-vy*math.cos(a)+vx*math.sin(a)),
                        y+radius*(vx*math.cos(a)+vy*math.sin(a))))
        hpath(sides[0]+cap+sides[1][::-1],width=.7)
        # Fingernail contour set within rounded pad, following distal axis.
        nail_center=(x-vx*1.6,y-vy*1.6);n=(-vy,vx)
        nail=[]
        for i in range(20):
            a=2*math.pi*i/20
            nail.append((nail_center[0]+vx*math.cos(a)*1.75+n[0]*math.sin(a)*radius*.60,
                         nail_center[1]+vy*math.cos(a)*1.75+n[1]*math.sin(a)*radius*.60))
        hpath(nail,width=.43)
        # A short joint crease at the second knuckle, following its cross-axis.
        k=12*2
        if k<len(center):
            x,y=center[k];vx,vy=tangents[k];r=half[k]*.62
            hstroke([(x-vy*r,y+vx*r),(x+vy*r,y-vx*r)],width=.46)

    def opened_digits():
        # Index through little finger, rooted at palm. Starting distal points
        # fold into the grip; each digit length and splay are independent.
        # Stagger their release without introducing extra digits.
        poses=[
          (((106,25),(105,29),(108,33),(112,34)),
           ((106,25),(96,24),(89,23),(83,22)),(5.7,5.1,4.6,4.0)),
          (((106,31),(104,35),(110,39),(114,37)),
           ((106,31),(94,31),(85,31),(78,31)),(6.2,5.6,4.8,4.2)),
          (((109,37),(108,41),(114,44),(117,41)),
           ((109,37),(99,39),(90,40),(83,40)),(5.8,5.2,4.5,3.9)),
          (((112,42),(112,46),(118,48),(120,44)),
           ((112,42),(105,44),(99,47),(93,49)),(5.0,4.5,4.0,3.4)),
        ]
        for i,(folded,extended,widths) in reversed(list(enumerate(poses))):
            u=smooth((opening-.05*i)/(.85-.05*i))
            joints=[(a[0]*(1-u)+b[0]*u,a[1]*(1-u)+b[1]*u) for a,b in zip(folded,extended)]
            finger_shape(joints,widths)
    # Thin ground shadow only; do not make the light plastic casing black.
    if pose>.35:
        ellipse((46+dx,57.8+dy,120+dx,60.8+dy),0,None)
    # Right hand underneath and behind the device, in a palm-supported grip.
    # The wrist is narrower than the palm, with smooth thenar/hypothenar curves.
    # Far fingers are rounded, staggered, and foreshortened around the lower rim.
    if release<.999 and t>0:
        if opening>.09:opened_digits()
        palm=bezier((137,4.3),(130.4,5.8,126.1,7.9,120.9,9.8),
            (116.5,11.4,112.5,11.3,108.5,13.5),(103.4,16.4,98.9,20.0,95.7,24.4),
            (92.3,29.0,89.0,34.8,89.7,40.1),(89.9,46.9,94.6,51.8,101.0,54.0),
            (109.0,56.5,115.7,51.5,120.1,45.8),(124.7,40.0,127.2,34.4,130.6,29.2),
            (132.9,25.8,135.7,23.1,138.0,21.1))
        hpath(palm,width=.9)
        # Tapered wrist, thenar mound, the curved web between thumb and index.
        hstroke(bezier((127.5,11.1),(124.8,12.7,122.5,13.6,119.7,14.1)),width=.62)
        hstroke(bezier((132.1,20.3),(128.0,21.0,124.8,22.4,122.0,24.6)),width=.56)
        hstroke(bezier((116.9,14.4),(111.3,16.0,105.3,20.4,103.2,24.6)),width=.58)
        hstroke(bezier((112.7,19.1),(110.1,21.6,108.9,23.5,108.2,26.4)),width=.56)
        # Three visible support fingertips; remaining index is behind the case.
        # Only a small curved rim emerges below, never a flat rectangular digit.
        if opening<=.09:
            for x,y,w,drop in [(92.6,54.8,6.1,4.0),(100.5,54.4,7.0,5.0),(109.3,53.8,7.1,4.7)]:
                f=bezier((x,y),(x-.2,y+1.9,x+.1,y+drop,x+2.0,y+drop+.55),
                         (x+3.8,y+drop+1.1,x+w,y+drop-.8,x+w,y+1.0),
                         (x+w,y-.8,x+2.0,y-1.0,x,y))
                hpath(f,width=.72,ox=loosen*4.2,oy=-loosen*2.8)
    # Flipper case: diagonal left nose, faceted shell, flat fascia, rounded right.
    # Width/height ~2.3:1; the LCD is ~37% case width, D-pad ~22%.
    base=bezier((54.2,27.4),(59.0,27.1,101.6,27.1,111.8,27.5),
        (115.0,27.7,117.8,30.3,118.6,33.6),(119.7,37.7,120.4,48.8,120.1,54.9),
        (119.8,58.2,117.8,59.7,114.8,59.8),(96.0,60.1,65.6,60.0,49.1,59.4),
        (45.7,58.9,42.9,55.2,40.9,51.8),(38.9,48.7,37.9,45.7,39.1,42.8),
        (42.9,37.8,48.7,31.6,51.6,28.8),(52.4,28.1,53.3,27.5,54.2,27.4))
    route(base,255,0,.9)
    # Front-face bevel, angled shoulder, lower straight side-wall seam.
    face=bezier((55.6,29.0),(66.3,28.6,101.8,28.6,111.3,29.0),
        (114.0,29.2,115.7,32.4,116.2,35.9),(116.8,41.8,117.4,48.1,116.8,50.0),
        (116.5,51.7,115.5,52.1,113.8,52.3),(96.4,52.7,69.1,52.6,49.2,52.6),
        (46.2,52.5,42.8,48.1,41.4,44.4),
        (44.7,39.3,50.1,33.1,54.2,29.8),(54.7,29.3,55.1,29.1,55.6,29.0))
    # The light-toned shell reads as white at 1 bit. A tiny line at beveled nose.
    ll(face,0,.56)
    ll(bezier((42.9,50.5),(45.4,54.9,47.2,56.0,49.1,56.2),
        (73.2,56.8,100.4,56.8,116.3,56.3)),0,.56)
    for x in range(48,59,2):
        ll([(x,54.6),(x+1,55.2)],0,.42)
    # LCD bezel follows the reference position, proportion and rounded corners.
    rr((59.1,29.6,89.2,45.7),255,0,.8,1.45)
    rr((60.0,30.4,88.6,44.7),255,0,.53,.65)
    # Render a tiny, geometrically faithful version of the existing 1.8-style
    # Radio Two splash into the LCD. The actual view takes over when zoom ends.
    sx0,sy0=60.25,30.55
    scale=28.0/128.0
    def sx(x):return sx0+x*scale+dx
    def sy(y):return sy0+y*scale+dy
    def screen_line(coords,width=.36):line([(sx(x),sy(y)) for x,y in coords],width=width)
    rect((sx(4),sy(23),sx(59),sy(57)),255,0,.42,.42)
    screen_line([(12,23),(34,5)],.43)
    rect((sx(8),sy(27),sx(55),sy(35)),255,0,.34)
    for x in range(10,54,4):screen_line([(x,28),(x,31)],.3)
    screen_line([(33,28),(33,34)],.34)
    for y in range(39,54,3):screen_line([(9,y),(34,y)],.34)
    ellipse((sx(40),sy(37),sx(52),sy(49)),255,0,.4)
    screen_line([(46,39),(48,41)],.32)
    ellipse((sx(44),sy(51),sx(48),sy(55)),0,None)
    text(sx(65),sy(13),'RADIO TWO',2.05)
    text(sx(65),sy(27),'1.24',1.95)
    text(sx(65),sy(40),'OK: Start',1.85)
    text(sx(65),sy(52),'Dashboard',1.7)
    # Accurate circular directional pad (not a cross-shaped control), center
    # button, four inset triangle arrows, distinct small round Back and LED.
    ee((91.0,29.8,108.2,46.4),255,0,.82)
    ee((91.7,30.5,107.5,45.7),255,0,.48)
    ee((96.95,35.35,102.15,40.55),255,0,.74)
    def arrow(seq):
        route(seq,255,0,.54)
    arrow([(99.6,31.7),(98.1,33.9),(101.1,33.9)])
    arrow([(99.6,44.5),(98.1,42.3),(101.1,42.3)])
    arrow([(93.2,38.0),(95.4,36.5),(95.4,39.5)])
    arrow([(106.0,38.0),(103.8,36.5),(103.8,39.5)])
    ee((108.3,40.6,113.5,45.8),255,0,.7)
    ll(bezier((109.5,42.8),(111.6,42.1,112.5,43.0,111.2,44.0),(110.1,44.0)),0,.48)
    ll([(110.2,41.9),(109.4,42.8),(110.4,43.4)],0,.43)
    ee((89.6,45.1,90.9,46.4),255,0,.48)
    # Lower-face wordmark and microSD slot placed as in the hardware reference.
    # Small but legible italicized 3x5 casing lettering.
    glyphs={'F':("111","100","110","100","100"),'L':("100","100","100","100","111"),
            'I':("111","010","010","010","111"),'P':("110","101","110","100","100"),
            'E':("111","100","110","100","111"),'R':("110","101","110","101","101")}
    for j,ch in enumerate("FLIPPER"):
        for y,row in enumerate(glyphs[ch]):
            for x,bit in enumerate(row):
                if bit=='1':
                    xx=67.3+j*3.8+x+(4-y)*.23
                    yy=47.65+y*.88
                    rr((xx,yy,xx+.86,yy+.8),0,None)
    rr((96.2,57.0,107.3,58.2),0,None,r=.5)
    rr((93.6,57.1,95.0,58.1),255,0,.38,.2)
    ee((116.3,57.7,118.6,58.8),0,None)
    # The thumb arcs naturally in front of the upper-right case. The curved
    # nail, proximal joint fold, and rounded pad are independent of wrist
    # motion, while the other visible fingers remain behind/under the device.
    if release<.999 and t>0:
        def thumb_transform(seq):
            pivot=(115.0,23.5);theta=opening*.56
            c=math.cos(theta);sn=math.sin(theta)
            return [(pivot[0]+(x-pivot[0])*c-(y-pivot[1])*sn,
                     pivot[1]+(x-pivot[0])*sn+(y-pivot[1])*c) for x,y in seq]
        def thpath(seq,fill=255,outline=0,width=.72,ox=0,oy=0):
            hpath(thumb_transform(seq),fill,outline,width,ox,oy)
        def thstroke(seq,fill=0,width=.57,ox=0,oy=0):
            hstroke(thumb_transform(seq),fill,width,ox,oy)
        lift=loosen*2.25
        # Thumb broadens naturally at its base, tapering to a rounded
        # finger pad beside the LCD. A long oval nail is visible on its tip.
        thumb=bezier((116.4,19.8),(112.1,18.1,108.5,18.7,104.3,21.2),
            (100.2,23.6,96.3,25.3,92.4,25.9),
            (89.3,26.3,86.6,26.8,84.6,28.3),
            (82.7,29.6,82.4,31.7,83.5,33.2),
            (84.5,34.6,86.5,35.1,89.1,34.1),
            (91.8,33.2,95.2,31.8,98.7,30.6),
            (102.6,29.1,106.0,28.5,109.6,29.1),
            (112.5,29.7,116.2,26.9,117.3,23.9),
            (117.8,22.3,117.4,20.8,116.4,19.8))
        thpath(thumb,width=.87,ox=loosen*2.4,oy=-lift)
        nail=bezier((83.9,31.5),(84.4,29.5,85.6,28.3,87.8,28.3),
            (89.6,28.3,90.5,29.4,90.3,30.7),
            (90.2,32.1,88.1,33.6,86.1,33.7),
            (84.7,33.7,83.6,33.0,83.9,31.5))
        thpath(nail,255,0,.5,ox=loosen*2.4,oy=-lift)
        thstroke(bezier((94.6,26.0),(95.3,27.2,95.9,28.7,96.6,29.5)),
                width=.56,ox=loosen*2.4,oy=-lift)
        thstroke(bezier((96.5,25.5),(97.1,26.6,97.6,27.8,98.1,28.4)),
                width=.44,ox=loosen*2.4,oy=-lift)
        # Joint crease and thumb root at the palm.
        thstroke(bezier((108.6,22.0),(111.2,22.3,113.1,23.7,113.9,25.6)),
                width=.55,ox=loosen*2.4,oy=-lift)
        # Curled index / middle fingertips on lower-right case rim. The
        # fingertips are staggered, not duplicated or unnaturally straight.
        if opening<=.09:
            finger=bezier((121.0,36.6),(118.6,36.3,116.6,38.0,115.8,40.8),
                (114.8,44.1,115.5,46.7,117.3,47.4),
                (119.6,48.2,121.3,46.6,122.6,43.8),
                (123.6,41.6,123.7,38.2,121.0,36.6))
            hpath(finger,width=.75,ox=loosen*3.2,oy=-loosen*.9)
            nail2=bezier((116.9,42.2),(117.5,40.7,119.0,40.5,120.0,41.5),
                (120.8,42.5,120.4,44.1,119.2,45.4),
                (118.2,46.3,116.8,45.9,116.5,44.9),
                (116.4,43.7,116.6,43.0,116.9,42.2))
            hpath(nail2,width=.47,ox=loosen*3.2,oy=-loosen*.9)
            middle=bezier((119.7,47.4),(117.3,47.3,115.7,48.4,114.6,50.4),
                (113.6,52.3,113.4,54.4,114.7,55.5),
                (116.4,57.0,118.8,55.3,119.9,53.3),
                (121.0,51.3,121.7,48.5,119.7,47.4))
            hpath(middle,width=.7,ox=loosen*4.5,oy=-loosen*1.8)
            hstroke(bezier((115.7,51.3),(116.1,50.7,117.1,50.6,117.8,51.3),
                (118.2,52.0,117.8,53.3,116.9,54.0)),width=.44,ox=loosen*4.5,oy=-loosen*1.8)
    # Camera: gradual pan to center on device, then a faster zoom into its screen.
    # Final crop aligns with the screen. All crops operate at the supersampled scale.
    p=smooth((t-6300)/(ZOOM_START-6300))
    q=smooth((t-ZOOM_START)/(SPLASH-ZOOM_START))
    cx=64+7*p+(74.25-71)*q
    cy=32+2*p+(32.05-34)*q
    width=128-20*p-(108-27.4)*q
    height=width/2
    crop=im.crop((round((cx-width/2)*S),round((cy-height/2)*S),
                  round((cx+width/2)*S),round((cy+height/2)*S)))
    # Padding may occur only at the initial framing; camera never leaves world.
    # Crop from world bounds; white fill if a coordinate touches outside.
    # Render at native scale first, then paint a fixed one-bit footer with
    # crisp bitmap letters (no tiny anti-aliased glyphs or fuzzy edges).
    small=crop.resize((W,H),Image.Resampling.LANCZOS)
    out=small.point(lambda v:255 if v>=155 else 0).convert('1',dither=Image.Dither.NONE)
    footer=ImageDraw.Draw(out)
    footer.rectangle((0,56,127,63),fill=255)
    footer.line((0,56,127,56),fill=0)
    glyph={
      'P':("11110","10001","10001","11110","10000","10000","10000"),
      'O':("01110","10001","10001","10001","10001","10001","01110"),
      'K':("10001","10010","10100","11000","10100","10010","10001"),
      'r':("0000","0000","1011","1100","1000","1000","1000"),
      'e':("0000","0000","0110","1001","1111","1000","0111"),
      's':("0000","0000","0111","1000","0110","0001","1110"),
      't':("010","010","111","010","010","010","001"),
      'o':("0000","0000","0110","1001","1001","1001","0110"),
      'k':("1000","1000","1001","1010","1100","1010","1001"),
      'i':("1","0","1","1","1","1","1"),
      'p':("0000","0000","1110","1001","1110","1000","1000"),
      ' ':("000","000","000","000","000","000","000")}
    label="Press OK to skip"
    width=sum(len(glyph[c][0])+1 for c in label)-1
    x=(W-width)//2
    for ch in label:
        for y,row in enumerate(glyph[ch]):
            for xx,bit in enumerate(row):
                if bit=='1':footer.point((x+xx,57+y),fill=0)
        x+=len(glyph[ch][0])+1
    return out

def splash_preview():
    """Approximate the unchanged firmware splash for the GIF only.
    The device itself draws the actual splash using its native fonts."""
    im=Image.new('1',(W,H),255);d=ImageDraw.Draw(im)
    d.line([(12,23),(34,5)],fill=0)
    d.rounded_rectangle((4,23,58,56),radius=3,outline=0)
    d.rectangle((8,27,54,34),outline=0)
    for x in range(10,54,4):d.line([(x,28),(x,31)],fill=0)
    d.line([(33,28),(33,34)],fill=0)
    for y in range(39,54,3):d.line([(9,y),(34,y)],fill=0)
    d.ellipse((40,37,52,49),outline=0)
    d.line([(46,39),(48,41)],fill=0)
    d.ellipse((44,51,48,55),outline=0)
    mainfont=ImageFont.truetype("DejaVuSansCondensed-Bold.ttf",10)
    smallfont=ImageFont.truetype("DejaVuSansCondensed-Bold.ttf",8)
    d.text((65,12),"RADIO TWO",font=mainfont,fill=0)
    for y,label in [(27,"1.24"),(40,"OK: Start"),(52,"Dashboard")]:
        d.text((65,y),label,font=smallfont,fill=0)
    return im


def bits(img):
    return bytes(sum((img.getpixel((x+b,y))==0)<<b for b in range(8))
                 for y in range(H) for x in range(0,W,8))

def pack(data):
    # PackBits, 1-128 literal bytes (0..127), or 2-128 identical bytes (129..255).
    out=bytearray();p=0
    while p<len(data):
        j=p+1
        while j<len(data) and data[j]==data[p] and j-p<128:j+=1
        if j-p>=3:
            out.extend((257-(j-p),data[p]));p=j
        else:
            start=p;p=j
            while p<len(data) and p-start<128:
                j=p+1
                while j<len(data) and data[j]==data[p] and j-p<128:j+=1
                if j-p>=3:break
                p=min(j,start+128)
            out.append(p-start-1);out.extend(data[start:p])
    return bytes(out)

def main():
    # Dynamic 10 fps while placing and withdrawing, 6.25 fps for slow pan,
    # roughly 15 fps during rapid zoom. Independent packed frames.
    times=sorted(set(range(0,6500,100))|set(range(6500,ZOOM_START,160))|set(range(ZOOM_START,SPLASH,65))|{10799})
    frames=[render(t) for t in times]
    # Contact sheet with keyframes for design check.
    sheet=Image.new('RGB',(3*W*3,3*(H*3+20)),(233,233,233))
    sd=ImageDraw.Draw(sheet)
    for i,t in enumerate([0,900,2100,3900,4800,6400,8500,9850,10799]):
        x=(i%3)*W*3;y=(i//3)*(H*3+20)
        sheet.paste(render(t).resize((W*3,H*3),Image.Resampling.NEAREST).convert('RGB'),(x,y));sd.text((x+5,y+H*3+2),f'{t/1000:.2f} s',fill=(0,0,0))
    sheet.save('/tmp/rt111_intro_sheet.png')
    release_sheet=Image.new('RGB',(3*W*4,3*(H*4+20)),(233,233,233))
    rd=ImageDraw.Draw(release_sheet)
    for i,t in enumerate([3900,4200,4400,4600,4800,5000,5200,5500,5800]):
        x=(i%3)*W*4;y=(i//3)*(H*4+20)
        release_sheet.paste(render(t).resize((W*4,H*4),Image.Resampling.NEAREST).convert('RGB'),(x,y))
        rd.text((x+5,y+H*4+2),f'{t/1000:.2f} s',fill=(0,0,0))
    release_sheet.save('/tmp/rt111_release_sheet.png')
    # GIF preview uses exact native images enlarged via nearest-neighbor.
    frames[0].save('assets/intro_preview.gif',save_all=True,append_images=frames[1:]+[splash_preview()],
        duration=[b-a for a,b in zip(times,times[1:]+[SPLASH])]+[DURATION-SPLASH],loop=0,optimize=True)
    # Independent compressed frames, stored as an FAP file asset on SD,
    # not loaded in their entirety into the application's RAM.
    data=bytearray(b'RTA1');entries=[]
    for t,frame in zip(times,frames):
        compressed=pack(bits(frame))
        entries.append((t,len(compressed),len(data)))
        data.extend(compressed)
    print(len(frames),'frames',len(data),'bytes packed; max frame',max(e[1] for e in entries))
    assets=Path('radio_two/intro_assets');assets.mkdir(exist_ok=True)
    (assets/'intro.rta').write_bytes(data)
    out=['/* Generated frame index; regenerate with tools/make_intro_art.py. */',
         '#include "rt_intro_assets.h"',
         'const RtIntroFrame rt_intro_frames[]={']
    out.extend('    {%d,%d,%d},'%e for e in entries)
    out+=['};','const uint16_t rt_intro_frame_count=sizeof(rt_intro_frames)/sizeof(rt_intro_frames[0]);',
          f'const uint32_t rt_intro_frame_data_size={len(data)};',
          '']
    Path('radio_two/rt_intro_art.c').write_text('/* Copyright (C) 2026 TuringMindset\n * SPDX-License-Identifier: GPL-3.0-only\n * See LICENSE at the project root for terms and warranty disclaimer.\n */\n'+'\n'.join(out))
if __name__=='__main__':main()
