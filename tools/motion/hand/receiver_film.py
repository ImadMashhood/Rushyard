"""Rebuild time-resolved air motion from combine and football game film.

Original HALPE tracks remain screen-space observations. Derive camera-
translation-invariant channels and keep missing-data confidence. The C++
retarget layer is responsible for depth, reach, contact and foot constraints.
No network, training, third-party libraries or source footage required.
"""
import csv
import io
import json
import math
from pathlib import Path
from statistics import median
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[3]
LAB = ROOT / 'art/MotionLab'
OUT = ROOT / 'Unreal/Rushyard/Source/Rushyard/ReceiverFilmData.h'
RADIUS = 18
FPS = 30000/1001
# Match the independent validation split in air_calibrate.py.
HOLDOUT = [57115,57417,60338,60798]
TAKES = [14179,14520,58465,59725,60202,122362,55922,56482,120075,122180]

# Each row is a lane. The three columns correspond to gathering on the
# ground, receiving in stride and leaving the turf for the ball. Mirror
# the far side *after* applying confidence, including the feet.
SLOTS = [
    (0,3,12), (1,3,10), (0,3,13), (14,5,11),
    (14,5,10), (14,5,11), (0,3,13), (1,3,10),
]

def extract(archive, event, ref):
    start, center = int(event['start']), int(event['frame'])
    name = 'feet/qb-%06d/joints.csv'%start
    table = list(csv.DictReader(io.StringIO(archive.read(name).decode())))
    names = list(dict.fromkeys(r['joint'] for r in table))
    assert len(names)==26
    first = center - RADIUS
    rows = [{} for _ in range(RADIUS*2+1)]
    for row in table:
        n = int(row['frame']) - first
        if 0 <= n < len(rows):
            rows[n][row['joint']] = [float(row[k] or '0') for k in ('x','y','confidence')]
    frames = [[r[n] for n in names] for r in rows]
    return names, dict(start=start, first=first, event=center, eventIndex=RADIUS,
        fps=FPS, url=ref['url']+'&t='+str(int(first/FPS))+'s', notes=event['notes'],
        kind=event['event'], visibility=event['visibility'], frames=frames)

def bounded(x,a,b):
    return max(a,min(b,x))

def interpolate(values,n):
    """Reject occlusions. Weight low-confidence gaps down in the runtime."""
    good = [k for k,(_,_,score) in enumerate(values) if score>=.40]
    if not good: return (0,0,0)
    a = max((k for k in good if k<=n),default=good[0])
    b = min((k for k in good if k>=n),default=good[-1])
    t = 0 if b==a else (n-a)/(b-a)
    x,y,q = [v+t*(w-v) for v,w in zip(values[a],values[b])]
    return x,y,q*max(0,1-.17*min(abs(n-a),abs(n-b)))

def smoothed(points):
    filled = [interpolate(points,k) for k in range(len(points))]
    for n in range(len(points)):
        chunk = [filled[bounded(n+k,0,len(points)-1)] for k in range(-2,3)]
        # A low-confidence point cannot pull the limb across an occluding body.
        weights = [w*(.001+p[2]) for p,w in zip(chunk,[1,4,6,4,1])]
        def axis(i):
            return sum(p[i]*w for p,w in zip(chunk,weights))/sum(weights)
        yield axis(0),axis(1),axis(2)

def derive(names,take):
    # Preserve the original observations for inspection. Stop fitting at
    # first occlusion by a pile and cross-fade into the in-game follow-through.
    fps=take.get('effectiveFps',take['fps'])
    ratio = round(fps/FPS)
    assert abs(fps/FPS-ratio)<.01
    assert take['eventIndex']==ratio*RADIUS
    last = take.get('fitEnd', take['first']+2*ratio*RADIUS)-take['first']
    active = take['frames'][:last+1]
    points = {name:list(smoothed(series)) for name,series in zip(names,zip(*active))}
    result=[]
    for n in range(len(active)):
        def p(name): return points[name][n]
        def mid(name,i=1): return .5*(p('left_'+name)[i]+p('right_'+name)[i])
        scale = 50/max(12,math.hypot(mid('hip')-mid('shoulder'),mid('hip',0)-mid('shoulder',0)))
        # A changing projection makes a shoulder line unreliable near profile.
        # Use the signed vertical differential rather than atan(dy/dx).
        sign = bounded((p('right_shoulder')[0]-p('left_shoulder')[0])*scale/12,-1,1)
        sway = bounded(scale*(mid('shoulder',0)-mid('hip',0))*sign,-20,20)
        bank = bounded(scale*(p('right_shoulder')[1]-p('left_shoulder')[1]),-14,14)
        stride = bounded((max(p('left_ankle')[1],p('right_ankle')[1])-mid('hip'))*scale,45,108)
        separation = bounded(scale*math.dist(p('left_wrist')[:2],p('right_wrist')[:2]),0,80)
        # A hidden far hand must not force the visible arm out to an
        # arbitrary width extrapolated from a later frame in the shot.
        both=bounded((min(p('left_wrist')[2],p('right_wrist')[2])-.25)*2.5,0,1)
        row = [sway,bank,stride,17+(separation-17)*both]
        for side in ('left_', 'right_'):
            wrist, elbow, shoulder, hip, knee, ankle, heel, toe = [
                p(side+x) for x in ('wrist','elbow','shoulder','hip','knee','ankle','heel','big_toe')]
            def angle(a,b,c):
                u=math.atan2(b[1]-a[1],b[0]-a[0])
                v=math.atan2(c[1]-b[1],c[0]-b[0])
                return math.degrees(math.acos(bounded(math.cos(u-v),-1,1)))
            arm = min(wrist[2],elbow[2],shoulder[2])
            leg = min(knee[2],hip[2],ankle[2])
            # Source notes identify the far release as torso-only and
            # the wind-up at 56564 as partially obscured by the helmet.
            arm_mask=0 if take['start']==122180 else .52 if take['start']==56482 else 1.
            leg_mask=0 if take['start']==122180 else 1.
            row += [bounded(scale*(mid('shoulder')-wrist[1]),-72,75),
                    bounded(scale*(mid('shoulder')-elbow[1]),-42,40),
                    bounded(angle(shoulder,elbow,wrist),6,140),
                    bounded(angle(hip,knee,ankle),0,129),
                    bounded(scale*(mid('hip')-knee[1]),-51,15),
                    bounded(scale*(toe[1]-heel[1]),-16,23)*bounded((min(heel[2],toe[2])-.32)*3,0,1),
                    arm_mask*bounded((arm-.25)*2.5,0,1),leg_mask*bounded((leg-.25)*2.5,0,1)]
        result.append(row)
    baseline=median(r[2] for r in result)
    # Preserve timing, retain the direction of changing load within each take.
    # Quantization keeps all channels within hundredths of a cm/degree.
    for r in result: r[2] = bounded(r[2]-baseline,-14,12)
    # For truncated clips the runtime fades the last fitted sample down
    # at the trusted endpoint. Do not re-introduce occluded observations.
    return [[round(v*100) for v in result[min(last,n*ratio)]] for n in range(2*RADIUS+1)]

def build():
    with (LAB/'events.csv').open() as f:
        events = {int(row['start']):row for row in csv.DictReader(f) if row['event'] in ('catch','release')}
    with (LAB/'references.csv').open() as f:
        refs = {int(row['start']):row for row in csv.DictReader(f) if row['file']=='qb.mp4'}
    assert not set(HOLDOUT).intersection(TAKES)
    source = [take for lane in SLOTS for take in lane]
    mirrored = [i//3>4 for i in range(len(source))]
    assert len(source)==24
    with ZipFile(LAB/'Tracking.zip') as z:
        names,tracks = zip(*(extract(z,events[t],refs[t]) for t in TAKES))
    assert all(n==names[0] for n in names)
    game=json.loads((LAB/'GameCatches.json').read_text())
    assert names[0]==game['joints']
    tracks += tuple(game['tracks'])
    for i,take in enumerate(source):
        assert tracks[take]['kind']=='catch'
        assert (tracks[take].get('form')=='jump')==(i%3==2)
    meta=dict(joints=names[0],tracks=tracks,source=source,mirrored=mirrored,holdout=HOLDOUT)
    fit_ends=[round(1000*(t['fitEnd']-t['event'])/t['effectiveFps']) if 'fitEnd' in t else 600 for t in tracks]
    (LAB/'ReceiverFilm.json').write_text(json.dumps(meta,separators=(',',':'))+'\n')
    lines = ['// Generated by tools/motion/hand/receiver_film.py. HALPE26, 30000/1001 Hz.','#pragma once',
        'namespace RushFilm {',
        f'inline constexpr int TakeCount={len(tracks)}, SlotCount={len(source)};',
        'inline constexpr unsigned char Choice[SlotCount] = {'+','.join(map(str,source))+'};',
        'inline constexpr bool Mirrored[SlotCount] = {'+','.join(str(x).lower() for x in mirrored)+'};',
        'inline constexpr short FitEndMs[TakeCount] = {'+','.join(map(str,fit_ends))+'};',
        'inline constexpr short Measurements[TakeCount][37][20] = {']
    for t in tracks:
        rows=derive(names[0],t)
        lines.append('    { // %s frame %d'%(t['kind'],t['event']))
        for row in rows:
            assert len(row)==20 and max(map(abs,row))<32767
            lines.append('        {'+','.join(map(str,row))+'},')
        lines.append('    },')
    OUT.write_text('\n'.join(lines+['};','}'])+'\n')
    print('Baked',len(tracks),'tracked windows,',sum(len(t['frames']) for t in tracks),'frames,',len(source),'catch slots')

if __name__=='__main__': build()
