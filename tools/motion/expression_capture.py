"""Retarget GEM-X football film and CMU performances as compact upper-body and planted-foot tracks.

Run with Python 3, scipy and numpy. Raw BVH stays in the cache. Index values are
zero-based sample numbers including the BVH T pose. Timing stays relative to the
lead athlete in each clip. See docs/expression-capture.md for limitations.
"""
import argparse
import functools
import hashlib
import json
from pathlib import Path
import sys
import urllib.request

import numpy as np
from scipy.ndimage import gaussian_filter1d as smooth

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'Training'))
from cmu_stride import read_bvh

CACHE = Path.home()/'.cache/rushyard-athlete/expression'
REV = '09a07f54f3bbb58797325f009282d0b2048a2871'
MIRROR = 'una-dinosauria/cmu-mocap'
HEADER = ROOT/'Unreal/Rushyard/Source/Rushyard/ExpressionTracks.h'
MANIFEST = ROOT/'art/MotionLab/Expressions.json'

def get(path, name, fetch):
    file = CACHE/name
    if not file.exists():
        if not fetch:
            raise FileNotFoundError(f"Run with --fetch to obtain {name}.")
        CACHE.mkdir(parents=True, exist_ok=True)
        with urllib.request.urlopen(f'https://raw.githubusercontent.com/{MIRROR}/{REV}/{path}', timeout=40) as response:
            file.write_bytes(response.read())
    return file

def path_for(key):
    return f"data/{int(key.split('_')[0]):03d}/{key}.bvh"

def store(path, text):
    # A repeat audit should not trigger a full C++ recompile.
    if not path.exists() or path.read_bytes() != text.encode():
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(text.encode())

@functools.cache
def load(key):
    path = get(path_for(key), key+'.bvh', FETCH)
    pos, fps = read_bvh(path)
    assert abs(fps-120)<.01
    return pos, hashlib.sha256(path.read_bytes()).hexdigest()

def window(spec, count):
    key, first = spec.split(':')
    first = int(first)
    source, sha = load(key)
    stop = min(len(source['Hips']), first+count)
    assert first>0 and stop-first>=.68*count, (key, first, stop)
    meta = dict(clip=key, first=first,last=stop,fps=120,source=INDEX[key],sha256=sha,
                url=f'https://github.com/{MIRROR}/blob/{REV}/{path_for(key)}')
    p = {name: smooth(v[first-1:stop], 2, axis=0) for name,v in source.items()}
    # Average initial facing in the horizontal plane. Convert the source scale
    # using measured leg lengths. X runs forwards, Y right and Z up in cm.
    left = (p['LeftUpLeg']-p['RightUpLeg'])[:50].mean(axis=0)
    left[1] = 0
    left /= np.linalg.norm(left)
    up = np.array([0.,1.,0.])
    basis = np.stack([np.cross(left,up),-left,up],axis=1)
    leg = np.linalg.norm(p['LeftUpLeg'][0]-p['LeftLeg'][0]) + np.linalg.norm(p['LeftLeg'][0]-p['LeftFoot'][0])
    p = {k:(v-p['Hips'][0])@basis*(94.1/leg) for k,v in p.items()}
    return p,meta

def unit(m):
    return m/np.maximum(.001,np.linalg.norm(m,axis=1,keepdims=True))

def dot(a,b):
    return (a*b).sum(axis=1)

def bend(a,b):
    return np.degrees(np.arctan2(a,b))

def resample(values, n):
    a = np.linspace(0,1,len(values))
    b = np.linspace(0,1,n)
    return np.stack([np.interp(b,a,v) for v in values.T],axis=1)

def upper(p):
    # Independent shoulder and hip axes keep torso winding through the step.
    across = unit(p['RightArm']-p['LeftArm'])
    hips = unit(p['RightUpLeg']-p['LeftUpLeg'])
    trunk = unit(p['Neck']-p['Hips'])
    head = unit(p['Head']-p['Neck'])
    fore = unit(np.cross(across,trunk))
    across = unit(np.cross(trunk,fore))
    body = [
        -bend(dot(trunk, np.cross(hips,[0,0,1])),trunk[:,2]),
        bend(across[:,1]*hips[:,0]-across[:,0]*hips[:,1],dot(across,hips)),
        -bend(across[:,2],np.hypot(*across[:,:2].T)),
        -bend(dot(head,fore),dot(head,trunk)),
        bend(dot(head,across),dot(head,trunk)),
    ]
    out = [np.clip(v,-bound,bound) for v,bound in zip(body,[25,36,18,28,20])]
    for sign, side in [(-1,'Left'),(1,'Right')]:
        arm = unit(p[side+'ForeArm']-p[side+'Arm'])
        wrist = unit(p[side+'Hand']-p[side+'ForeArm'])
        f,z = dot(arm,fore),-dot(arm,trunk)
        raise_arm = bend(f,z)
        # A hand reaching over a shoulder can wrap at ±180° near the crown.
        raise_arm = np.where(raise_arm<-110,raise_arm+360,raise_arm)
        # When the bicep is almost perpendicular to the sagittal plane,
        # atan2 can swing through a half-turn between two measured samples.
        # A wider local tangent estimate carries the twist through that arc.
        raise_arm=np.clip(raise_arm,-34,162)
        near_axis=np.clip((.82-np.hypot(f,z))/.4,0,1)
        long_arc=smooth(raise_arm,12)
        raise_arm+=near_axis*(long_arc-raise_arm)
        out += [
            raise_arm,
            np.clip(np.degrees(np.arcsin(np.clip(sign*dot(arm,across),-1,1))),5,77),
            np.clip(np.degrees(np.arccos(np.clip(dot(arm,wrist),-1,1))),10,124),
            np.clip(np.degrees(np.arcsin(np.clip(-sign*dot(wrist,across),-1,1))),0,53),
        ]
    a=smooth(np.stack(out,axis=1),5,axis=0)
    for col in (5,9):
        # Bound angular velocity across the shoulder singularity in both
        # time directions, avoiding a one-way phase lag on fast reaches.
        v=a[:,col]
        hi=v.copy()
        lo=v.copy()
        for i in range(1,len(v)):
            hi[i]=max(hi[i],hi[i-1]-6.0)
            lo[i]=min(lo[i],lo[i-1]+6.0)
        for i in reversed(range(len(v)-1)):
            hi[i]=max(hi[i],hi[i+1]-6.0)
            lo[i]=min(lo[i],lo[i+1]+6.0)
        a[:,col]=smooth((hi+lo)*.5,2.5)
    return a

def runs(mask):
    transitions=np.where(np.diff(np.r_[False,mask,False].astype(int)))[0]
    return transitions.reshape((-1,2))

def cleats(p):
    # Preserve actual changes of support. Compress paths into the small patch
    # available at each athlete's mark. A shoe can translate only during
    # swing. Any first/last support phases merge into the neutral stance.
    n = len(p['Hips'])
    scale = np.minimum([.75,.90], [34,28]/np.maximum(np.ptp(p['Hips'][:,:2],axis=0),1))
    result=[]
    for side in ['Left','Right']:
        ankle = p[side+'Foot']
        toe = p[side+'ToeBase']
        h = np.minimum(ankle[:,2]-np.percentile(ankle[:,2],4),
                       toe[:,2]-np.percentile(toe[:,2],4))
        h = smooth(np.clip(h-.6,0,30),2)
        swing = np.linalg.norm(np.gradient(toe[:,:2],axis=0)*120,axis=1)
        contact = (h<2.8) & (swing<60)
        for a,b in runs(~contact):
            if b-a<8: contact[a:b]=True
        for a,b in runs(contact):
            if b-a<7: contact[a:b]=False
        support=list(runs(contact))
        xy=toe[:,:2]-toe[:,:2].mean(axis=0)
        xy=xy*np.minimum(scale,[43,27]/np.maximum(np.ptp(xy,axis=0),1))
        xy=np.clip(xy,[-21,-11],[23,12])
        # Interpolate the unweighted foot through its measured swing. Pin
        # the contacts to the median toe location to remove marker chatter.
        for a,b in support:
            target=np.median(xy[a:b],axis=0)
            xy[a:b]=target
            h[a:b]=0
        pivot = .5*(ankle+toe)
        # A traveling walk would pull the departing foot back when a clip
        # loops. Recenter across the last lifted stride instead of skating.
        if len(support)>=2:
            (a,b),(c,d)=support[0],support[-1]
            xy[:b]=0
            xy[c:]=0
        for a,b in runs(~contact):
            before = xy[a-1] if a else np.zeros(2)
            after = xy[b] if b<n else np.zeros(2)
            v=np.linspace(0,1,b-a+2)[1:-1,None]
            offset=pivot[a:b,:2]-(1-v)*pivot[a,:2]-v*pivot[b-1,:2]
            u=v*v*(3-2*v)
            xy[a:b]=(1-u)*before+u*after+v*(1-v)*np.clip(offset,-20,20)
        pitch=bend(toe[:,2]-ankle[:,2],np.linalg.norm((toe-ankle)[:,:2],axis=1))
        pitch=np.clip(pitch-np.median(pitch[h<2.8]) if np.any(h<2.8) else pitch,-28,18)
        pitch*=np.clip(h/5,0,1)
        result.extend([*xy.T,h*.90,pitch])
    # Use smooth lateral load on the hips in addition to travel.
    root=p['Hips'][:,:2]
    residual=root-smooth(root,24,axis=0)
    center=(root-(root.min(axis=0)+root.max(axis=0))*.5)*scale
    center+=residual*(1-scale)
    z=p['Hips'][:,2]
    dip=np.clip((z-np.percentile(z,88))*.84,-17,0)
    result.extend([*np.clip(center,-17,17).T,dip])
    return smooth(np.stack(result,axis=1),2,axis=0)

def skeleton(p):
    joints = ['Hips','Spine','Spine1','Neck','Head']
    for joint in ['Shoulder','Arm','ForeArm','Hand','UpLeg','Leg','Foot','ToeBase']:
        joints.extend([s+joint for s in ('Left','Right')])
    v=np.stack([p[k][::4] for k in joints],axis=1)
    # Follow travel while keeping a little of the side-to-side displacement.
    v[:,:,:2]-=smooth(v[:,0,:2],6,axis=0)[:,None,:]
    projected=np.stack([-.85*v[:,:,1]+.527*v[:,:,0],-v[:,:,2]],axis=-1)
    projected-=(projected.max(axis=(0,1))+projected.min(axis=(0,1)))*.5
    projected=256+np.minimum(2.0,235/np.max(np.abs(projected)))*projected
    return np.concatenate((np.round(projected).astype(int),np.ones((*v.shape[:2],1),int)),axis=2).tolist()

def kicking_tracks(manifest):
    """Synchronize athletic balance and recovery to the live event.

    CMU kick samples describe timing and contralateral motion. A punt's ball
    path and knee extension need their own solve. For the two block drills
    the reference is a football player's high/low reach, not a block.
    """
    specs=[
        ('10_06',409,70,'CMU soccer proxy · approach and counterbalance'),
        ('143_24',604,124,'CMU kick proxy · swing and recovery'),
        ('11_01',405,90,'CMU soccer proxy · plant and counterbalance'),
        ('10_05',298,90,'CMU soccer proxy · plant and counterbalance'),
        ('143_22',185,94,'CMU football catch proxy · low reach'),
        ('34_02',817,96,'CMU football catch proxy · high reach')]
    lines=['// Generated by tools/motion/expression_capture.py, CMU motion capture.',
           '// The data used in this project was obtained from mocap.cs.cmu.edu.',
           '// The database was created with funding from NSF EIA-0196217.',
           '#pragma once','namespace Yard::KickMotion::Study {',
           'inline constexpr short Movement[6][58][20]={']
    for i,(key,event,mark,label) in enumerate(specs):
        p,m=window(f'{key}:{event-44}',114)
        hips=unit(p['RightUpLeg']-p['LeftUpLeg'])
        fore=unit(np.cross(hips,[0,0,1]))
        limbs=[]
        for side in ['Left','Right']:
            thigh=unit(p[side+'Leg']-p[side+'UpLeg'])
            shin=unit(p[side+'Foot']-p[side+'Leg'])
            boot=unit(p[side+'ToeBase']-p[side+'Foot'])
            limbs.extend([np.clip(bend(dot(thigh,fore),-thigh[:,2]),-44,105),
                          -bend(np.linalg.norm(np.cross(thigh,shin),axis=1),dot(thigh,shin)),
                          np.clip(bend(boot[:,2],np.hypot(*boot[:,:2].T)),-58,37)])
        height=p['Hips'][:,2]
        hip=np.clip(height-np.median(height[:12]),-18,13)
        samples = np.c_[upper(p),smooth(np.stack(limbs+[hip],axis=1),1.35,axis=0)][::2]
        assert samples.shape==(58,20) and np.isfinite(samples).all()
        m.update(type=label,rate=30,startAt=mark-22,endAt=mark+35,frames=skeleton(p),eventAt=mark)
        manifest[f'RY{i+142:03}']=m
        lines.append('    { // %s, source anchor sample %d'%(key,event))
        for row in np.rint(samples*64).astype(int).tolist():
            lines.append('        {'+','.join(str(i) for i in row)+'},')
        lines.append('    },')
    lines+=['};','}','']
    store(HEADER.with_name('KickTracks.h'), '\n'.join(lines))

CAPTURE=ROOT/'Training/references/expression'
# Released game footage from DVIDS, downloaded with all audio streams excluded.
# source movie fps describes the archive playback clock.
DVIDS={
    629070: ('army-football-b-roll-2',30000/1001),
    947000: ('125th-army-navy-football-game-b-roll',60000/1001),
    947001: ('125th-army-navy-football-game-slowmotion-b-roll',30000/1001),
    947542: ('125th-army-navy-b-roll-package',60),
    990457: ('army-navy-game-2025',30000/1001),
}

def film(key, start, end):
    from expression_track import TAKES
    f=(CAPTURE.parent/'field' if key=='carrier' else CAPTURE)/(key+'.npz')
    d=np.load(f)
    vid=629070 if key=='carrier' else TAKES[key][0]
    slug,hz=DVIDS[vid]
    good=(d['ids']>=start)&(d['ids']<=end)
    assert np.array_equal(d['ids'][good],np.arange(start,end+1)),key
    xy=d['observed'][0,good].astype(float)
    xyz=d['xyz'][0,good].astype(float)
    projected=xyz@d['K'].T
    proj=projected[:,:,:2]/projected[:,:,2:]
    ok=(xy[:,:,2]>.35)&(np.linalg.norm(proj-xy[:,:,:2],axis=2)<d['boxes'][good,0,2:]*.16)
    roles=[12,13,14,40,41,42,67,72]
    coverage=ok[:,roles].mean()
    legs=ok[:,[68,69,73,74]].mean()
    # GEM-X places the athlete in the moving camera coordinate frame. Drop
    # camera translation. Turn the fitted body into centimetres in the same
    # forward / right / up axes as the field. Keep torso counter-rotation.
    across=xyz[:,72]-xyz[:,67]
    across[:,1]=0
    across=unit(across)
    up=np.array([0.,-1.,0.])
    forward=unit(np.cross(up,across))
    def model(j):
        seg=xyz[:,j]-xyz[:,0]
        visible=ok[:,j]
        out=np.stack([dot(seg,forward),dot(seg,across),seg@up],axis=1)*100
        if visible.sum()>3 and j in (12,13,14,40,41,42,67,68,69,72,73,74):
            # Interpolate occlusions between two observations. Don't pull
            # a hidden joint from a second athlete into this chain.
            x=np.arange(len(out))
            for col in range(3):
                out[:,col]=np.interp(x,x[visible],out[visible,col])
        return smooth(resample(out,int(round((len(out)-1)*120/hz))+1),2,axis=0)
    mapped={'Hips':model(0),'Neck':model(4),'Head':model(7)}
    for side,a,k in [('Left',12,67),('Right',40,72)]:
        for name,j in [('Arm',a),('ForeArm',a+1),('Hand',a+2),('UpLeg',k),('Leg',k+1),('Foot',k+2),('ToeBase',k+4)]:
            mapped[side+name]=model(j)
    # Estimate stance height from the lower shoe. Restrict horizontal root
    # travel to the observed change of support so camera pans cannot drag
    # a planted player across the field.
    feet=np.stack([mapped[k+'Foot'] for k in ('Left','Right')],axis=1)
    root=-smooth(feet[:,:,2].min(axis=1),5)
    hip=-smooth(feet[:,:,:2].mean(axis=1),12)*[.25,.50]
    for name,v in mapped.items():
        mapped[name]=v+np.c_[hip,root]
    meta=dict(video=vid,first=start,last=end,fps=hz,rate=hz,cleared=True,
        url=f'https://www.dvidshub.net/video/{vid}/{slug}',
        source=f'DVIDS {vid} · {key}',type='GEM-X · football',track=key,
        sha256=hashlib.sha256(f.read_bytes()).hexdigest(),frames=xy.round(3).tolist(),
        upperObserved=round(coverage,3),lowerObserved=round(legs,3))
    return mapped, meta

# One hand may be tucking the ball or executing a gameplay action even
# when both hands are free in the recording. Names are the resulting moves.
RUN=[
    ('Pylon signal', ('join',12105,12154), None),
    ('Sideline wing', ('flag',4669,4699), None),
    ('Cross-body flash', ('overrun',5374,5412), None),
    ('Bank through the line', ('carrier',2201,2260), None),
    ('Outside lean', ('peel',8135,8192), None),
    ('Kick clear', ('shed',5543,5604), None),
    ('Skip the wrap', ('carrier',2111,2169), None),
    ('Dip the shoulder', ('overrun',5405,5456), None),
    ('Tuck through traffic', ('shed',5503,5553), None)]
PROPS=['Display','Carry','Drop','Spike','Toss','Carry','Display','Drop','Toss','Spike']
SCORE=[
    ('End zone fist',('flag',4668,4706),None),
    ('Show the catch',('offering',3544,3594),None),
    ('Open arms',('arms',9308,9391),None),
    ('Sideline spike',('raise8',7881,7983),None),
    ('Toss to the stands',('join',12105,12164),None),
    ('Shoulder to shoulder',('knock',5198,5252),('stride',4285,4332)),
    ('Two up',('roar',1554,1628),('echo',1554,1628)),
    ('Fist and flex',('taps26',8093,8211),('raise8',7880,7983)),
    ('Spread the line',('arms',9325,9409),('knock',5196,5249)),
    ('Goal line chorus',('echo',1567,1635),('roar',1567,1635))]

# These names identify the rendered response, including gameplay-specific
# direction and gaze. Their emotional interpretation is part of the game.
EVENTS={
    42:('Double nod',('stride',4286,4329)),
    43:('Tap the badge',('taps26',8101,8188)),
    44:('Chin up',('offering',3549,3596)),
    45:('Quiet fist pull',('knock',5206,5249)),
    46:('Look back salute',('raise8',7893,7950)),
    47:('Punch the sky',('join',12112,12170)),
    48:('Two sky presses',('echo',1554,1646)),
    49:('Power stomp',('step16',5651,5769)),
    50:('Take a bow',('jumpup',14711,14797)),
    51:('Hear the stands',('arms',9319,9396)),
    52:('No gain',('claim',5600,5660)),
    67:('Slow head shake',('dejected',14486,14604)),
    68:('Hands to hips',('reset',6468,6551)),
    69:('Check the turf',('trudge',14216,14334)),
    70:('Rub the helmet',('beatdeep',5401,5485)),
    71:('Lost breath',('standby',4251,4369)),
    72:("Can't believe it",('walkoff',14236,14354)),
    73:('Throw hands down',('jumpup',14708,14826)),
    74:('Frustrated stamp',('trudge',14241,14324)),
    75:('Ask the sky',('reset',6498,6585)),
    76:('Fold in half',('dejected',14521,14599)),
    77:('Missed wrap',('beatdeep',5434,5519))}
STEPS=[('stride',4285,4332),('jumpup',14708,14826),('standby',4251,4369),('arms',9328,9410)]


def build():
    manifest, descriptor, table = {},[],[]
    def store_track(track):
        assert np.isfinite(track).all() and track.shape[1]==24
        row=(len(table),len(track))
        table.extend(np.rint(track*64).astype(int).tolist())
        return row
    def from_film(key, first, last, **extra):
        p,meta=film(key,first,last)
        # Reuse grounded changes of support from a football step when the
        # camera cuts off the boots. Record it separately in the source map.
        support=p
        if extra.get('ground') and (meta['lowerObserved']<.48 or np.max(cleats(p)[:,[2,6]])<1.5):
            support,info=film(*extra['ground'])
            info.pop('frames')
            meta['support']=info
        data=np.c_[upper(p),resample(cleats(support),len(p['Hips']))][::2]
        return store_track(data),meta
    assert len(EVENTS)==22 and len(RUN)==9 and len(SCORE)==10
    for i,number in enumerate([*range(12,21),*range(42,53),*range(67,78),*range(92,102)]):
        start, duration=(31,87) if number<=20 else (10,132) if number<=77 else (16,180)
        name,source,partner=(RUN[i] if number<=20 else SCORE[i-31] if number>=92 else (*EVENTS[number],None))
        ground=None if number<=20 else STEPS[i%len(STEPS)]
        lead,meta=from_film(*source,ground=ground)
        meta.update(title=name)
        if number>=92:
            meta.update(ball=PROPS[i-31])
        other=lead
        if partner:
            other,info=from_film(*partner,ground=STEPS[(i+1)%len(STEPS)])
            info.pop('frames')
            meta['partner']=info
        descriptor.extend([lead,other])
        meta.update(startAt=start,endAt=start+duration)
        manifest[f'RY{number:03}']=meta
    assert np.max(np.abs(table))<32767 and len(table)<65535
    lines=['// Generated by tools/motion/expression_capture.py from GEM-X football film.',
           '// DVIDS attribution, source ranges and inferred joints in docs/expression-capture.md.',
           '#pragma once','namespace Yard::Emotion::Capture {',
           'inline constexpr const char* RunTitles[]={'+','.join(json.dumps(x[0]) for x in RUN)+'};',
           'inline constexpr const char* ScoreTitles[]={'+','.join(json.dumps(x[0]) for x in SCORE)+'};',
           'struct Take { unsigned short first, count; };',
           'inline constexpr Take Takes[][2]={']
    lines+=['    {{%d,%d},{%d,%d}},'%(descriptor[i]+descriptor[i+1]) for i in range(0,len(descriptor),2)]
    lines+=['};','inline constexpr short Data[][24]={']
    lines+=['    {'+','.join(str(i) for i in row)+'},' for row in table]
    lines+=['};','}','']
    store(HEADER, '\n'.join(lines))
    kicking_tracks(manifest)
    store(MANIFEST, json.dumps(manifest, separators=(',', ':'), allow_nan=False)+'\n')
    print('41 gestures and 6 kick studies,',len(table),'60 Hz samples,',sum('video' in d for d in manifest.values()),'film leads')


if __name__=='__main__':
    arg=argparse.ArgumentParser()
    arg.add_argument('--fetch',action='store_true',help='Fetch missing CMU recordings from the pinned archive')
    FETCH=arg.parse_args().fetch
    index=get('cmu-mocap-index-text.txt','index',FETCH)
    INDEX={r.split('\t')[0]:r.split('\t')[1].strip() for r in index.read_text(errors='replace').splitlines() if '\t' in r}
    build()
