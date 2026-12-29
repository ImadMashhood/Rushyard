"""Bake the receiving library from the project's authored football stances.
Each entry has a full prepare, intercept and exit, on a 60 Hz clock.
This table supplies situation constraints. Regenerate the measured channels
that drive the same poses with receiver_film.py when source tracks change.
"""
from pathlib import Path
from catch_choices import sample

ROOT = Path(__file__).resolve().parents[3]
OUT = ROOT/'Unreal/Rushyard/Source/Rushyard/ReceiverKeys.h'
INTENTS = ('attack', 'secure', 'run')
LANES = ('ahead','front_right','right','back_right','behind','back_left','left','front_left')
LEVELS = ('scoop','waist','numbers','face','overhead')
BASES = ('gather','stride','pivot')

# Each sequence has five keys before contact and one at contact.
ENTRY = [
    'A b set load set set',
    'B a A b B a',
    'a B plant drag tap plant',
]
HEIGHT = [
    ('load','pick','pick','ready aim waist waist scoop scoop'),
    ('plant','load','tap','ready ready open waist waist basket'),
    ('set','set','rise','ready aim aim open chest chest'),
    ('rise','tap','rise','ready sky aim up face face'),
    ('top','fly','fly','sky spring spring up launch high'),
]
# Each technique has its own follow-through. Preserve the free arm and
# drive knee for RAC, or cover the ball before the possession handoff.
EXIT = [
    ['tap/pull set/lock load/cover plant/lock A/carry',
     'fly/pull tap/basket plant/lock B/carry a/drive',
     'tap/cross drag/pull plant/cover set/lock b/drive'],
    ['set/pull load/lock load/cover kneel/cover kneel/lock',
     'tap/basket plant/pull load/cover pick/lock kneel/cover',
     'drag/cross plant/pull pick/cover kneel/lock kneel/cover'],
    ['plant/pull tap/lock A/carry b/drive B/carry',
     'B/basket a/pull A/drive b/carry B/drive',
     'tap/cross drag/lock B/drive a/carry A/drive'],
]
# shoulder check, lead arm, counterbalance, trail knee and timing
LANE = [
    ('ready',0,0,0,0), ('aim',10,6,8,1), ('scan',24,12,16,3),
    ('scan',38,19,23,5), ('scan',46,23,29,6),
    ('scan',38,19,23,5), ('scan',24,12,16,3), ('aim',10,6,8,1),
]
# Hip load, turn and glove spread are independently timed. The compact
# gather shows the numbers first, the pivot opens early on the trailing leg.
TIMES = [
    [-24,-19,-14,-9,-4,0,4,9,15,22,29],
    [-22,-17,-11,-7,-3,0,3,7,12,18,24],
    [-29,-22,-16,-10,-5,0,5,10,16,23,30],
]
TURN = [[0,4,26,58,90,100,98,76,36,9,0],
        [0,0,13,44,80,100,85,58,20,0,0],
        [0,16,51,84,99,100,97,78,48,15,0]]
SPREAD = [[0,0,2,6,4,0,0,0,0,0,0],
          [0,0,0,3,7,0,0,0,0,0,0],
          [0,1,5,10,5,0,0,0,0,0,0]]
LOAD = [[0,-2,-7,-9,-4,0,-2,-6,-3,0,0],
        [0,1,-3,-5,0,0,1,-2,0,2,0],
        [0,-3,-8,-6,-3,0,-4,-7,-4,0,0]]

def track(intent, lane, level, variant):
    check,twist,spread,knee,advance=LANE[lane]
    high = level==4
    legs=ENTRY[variant].split()
    arms=HEIGHT[level][3].split()
    if lane:
        arms[0]=check
        if lane in (2,3,4,5,6):
            arms[1]='sky' if high else 'scan'
    if high:
        legs[2:5]=['load','rise','fly']
    elif level==0:
        legs[3:5]=['plant','load']
    legs[5]=HEIGHT[level][variant]
    beats=[l+'/'+a for l,a in zip(legs,arms)]+EXIT[intent][variant].split()
    if not high and beats[6].startswith('fly'):
        beats[6]='tap/pull'
    if high:
        beats[6]='fly/'+('high' if intent==0 else 'pull')
    if level==0:
        beats[6]='pick/basket'
    result=[]
    for i,beat in enumerate(beats):
        frame=TIMES[variant][i]
        if i<5:
            frame-=round((advance+2*high+(intent==0)*2)*(5-i)/5)
        elif i>5:
            frame+=round([0,5,-4][intent]*(i-5)/5)
        p=sample(beat)
        anticipation=(0,.47,1,.78,.31,0,0,0,0,0,0)[i]
        action=(0,0,.12,.55,1,1,.84,.48,.22,0,0)[i]
        recover=(0,0,0,0,0,0,.23,.7,1,.38,0)[i]
        p[1]+=round(action*[0,9,5][intent]+recover*[5,13,7][intent])
        p[2]=round(twist*anticipation+action*twist*.32-recover*[8,18,4][intent])
        p[3]=round(-spread*action*[.61,.27,.82][variant]+recover*(4 if variant==2 else -2))
        p[4]+=round(anticipation*[10,3,-5,-14,-21][level])
        p[5]+=round(action*([0,17,8][variant]+knee*.42+[8,0,4][intent]))
        p[6]+=round(action*[4,17,10][variant])
        p[9]-=round(action*(knee*.52+[0,13,8][variant]))
        p[10]+=round(action*[3,11,18][variant])
        p[12]+=round(action*spread*.54)
        p[13]-=round(anticipation*spread*1.4)
        p[14]+=round(anticipation*(spread+variant*8))
        p[17]+=round(action*[12,-7,4][intent]+anticipation*spread)
        p[18]+=round(spread*action)
        p[19]+=round(recover*[5,19,11][intent])
        # Convert the authored stances into the appropriate side in the bake.
        if lane>4:
            p[2]=-p[2];p[3]=-p[3]
            for start in [5,13]:
                p[start:start+8]=p[start+4:start+8]+p[start:start+4]
        weight=LOAD[variant][i]+round(action*[1,-3,0][intent])
        result.append((frame,*p,TURN[variant][i],SPREAD[variant][i],weight))
    assert all(a[0]<b[0] for a,b in zip(result,result[1:]))
    return tuple(result)

if __name__=='__main__':
    rows=['// Generated by tools/motion/hand/receiver_bank.py', '#pragma once',
          'namespace RushCatch {','inline constexpr short ReceiverKeys[360][11][25] = {']
    tracks=set()
    for t,decision in enumerate(INTENTS):
        for a,side in enumerate(LANES):
            for h,height in enumerate(LEVELS):
                for v,feet in enumerate(BASES):
                    seq=track(t,a,h,v)
                    tracks.add(tuple(row[1:22] for row in seq))
                    rows.append('  { // %03d %s %s %s %s'%(len(tracks),decision,side,height,feet))
                    rows.extend('    {'+','.join(map(str,row))+'},' for row in seq)
                    rows.append('  },')
    assert len(tracks)==360
    OUT.write_text('\n'.join(rows+['};','}'])+'\n')
