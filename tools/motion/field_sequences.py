"""Compile tracked multi-stride and 3D agility sequences, with source clocks.

Sprint data are sagittal observations, not a reconstructed 3D performance.
Retain both sides on one clock. Reject disconnected contacts and reserve
the benchmark shots. The C++ sampler evaluates the tracks at fractional
source frames; the planted sole is constrained after posing the whole body.
"""
import json
import tempfile
from pathlib import Path
import numpy as np

import calibrate
from benchmark import LAB, RESERVE, unpack

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / 'Training/references'
GAME = ROOT / 'Unreal/Rushyard/Source/Rushyard'


def filled(values, valid, low, high):
    v = np.where(valid, values, np.nan)
    good = np.isfinite(v) & (v >= low) & (v <= high)
    if good.sum() < 2:
        raise ValueError('no usable track')
    x = np.arange(len(v))
    y = np.interp(x, x[good], v[good])
    # Clamp isolated detector spikes before the low-pass, preserve endpoints.
    window = np.lib.stride_tricks.sliding_window_view(np.pad(y,1,mode='edge'),3)
    median = np.median(window,axis=-1)
    y = median + np.clip(y-median, -(high-low)*.09, (high-low)*.09)
    return np.convolve(np.pad(y,1,mode='edge'),[.16,.68,.16],'valid')


def norm(x):
    return np.linalg.norm(x,axis=-1)


def bend(u,v):
    return np.rad2deg(np.arccos(np.clip((u*v).sum(-1)/np.maximum(norm(u)*norm(v),1e-6),-1,1)))


def atan(x,y):
    return np.rad2deg(np.arctan2(x,y))


def run_track(raw,feet):
    p = calibrate.load(raw/'joints-corrected.csv',17)
    f = calibrate.load(feet/'joints.csv',26)
    conf = p[:,:,2]
    p = p[:,:,:2]
    pelvis = p[:,11:13].mean(1)
    top = p[:,5:7].mean(1)
    trunk = top-pelvis
    scale = 50/np.median(norm(trunk))
    def visible(*ids):
        return conf[:,ids].min(1)>.40
    core=visible(5,6,11,12)
    lean=filled(atan(trunk[:,0],-trunk[:,1]),core,-5,53)
    # Neck pitch proxy from the ear-to-shoulder vector; subtract the athlete's
    # neutral offset. Projected shoulder width supplies chest rotation.
    head=p[:,3:5].mean(1)-top
    look=filled(atan(head[:,0],-head[:,1]),core & (conf[:,3:5].max(1)>.40),-30,75)
    sway=filled((p[:,5,0]-p[:,6,0])*scale,core,-40,40)
    hip=filled((p[:,11,0]-p[:,12,0])*scale,core,-22,22)
    roll=filled((p[:,6,1]-p[:,5,1])*scale,core,-14,14)
    out=[lean,look-np.median(look),sway-np.median(sway),hip-np.median(hip),roll-np.median(roll)]
    for k in [0,1]:
        thigh=p[:,13+k]-p[:,11+k]
        ankle=p[:,15+k]
        rel=(ankle-pelvis)*scale
        ok=visible(11,12,13+k,15+k)
        x=filled(rel[:,0],ok,-115,85)
        # Use the take's stance extension as its vertical scale.
        y=filled(rel[:,1],ok,-30,133)
        lift=np.clip(88-y*88/np.percentile(y,93),0,79)
        knee=filled(bend(thigh,ankle-p[:,13+k]),ok,0,166)
        i=np.arange(len(p))
        d=norm(f[:,15:17,:2]-ankle[:,None,:])
        side=d.argmin(1)
        heel=f[i,24+side]
        toes=(f[i,20+side]+f[i,22+side])*.5
        tip=toes[:,:2]-heel[:,:2]
        pitch=filled(atan(-tip[:,1],tip[:,0]),(d.min(1)*scale<16)&(np.minimum(heel[:,2],toes[:,2])>.35)&(norm(tip)*scale>8),-162,36)
        arm=p[:,7+k]-p[:,5+k]
        fore=p[:,9+k]-p[:,7+k]
        shoulder=filled(atan(arm[:,0],arm[:,1]),visible(5+k,7+k)&(norm(arm)*scale>13),-104,72)
        fold=(atan(fore[:,0],fore[:,1])-atan(arm[:,0],arm[:,1])+180)%360-180
        elbow=filled(fold,visible(5+k,7+k,9+k)&(norm(fore)*scale>11),12,154)
        out.extend([x,lift,knee,pitch,shoulder,elbow])
    return np.column_stack(out)


def sprints(raw,feet):
    markers=[]
    calibrate.collect(raw,feet,markers)
    fps=json.loads((raw/'meta.json').read_text())['fps']
    # Use only adjacent measured stride pairs with a measured opposite
    # foot crossing midway through. Keep all intervening source frames.
    sides=[[float(indices[0]-phase[0]*duration*fps) for side,indices,phase,duration in markers if side==k] for k in [0,1]]
    runs=[]
    for a,b in zip(sides[0],sides[0][1:]):
        if not .36<(b-a)/fps<.51: continue
        if not any(.35<(r-a)/(b-a)<.65 for r in sides[1]): continue
        if not runs or runs[-1][-1]!=a: runs.append([a])
        runs[-1].append(b)
    for marks in runs:
        if len(marks)<4: continue
        m=run_track(raw,feet)
        first,last=int(marks[0])-1,int(marks[-1])+3
        block=m[first:last]
        # Toss sequences with implausible identity switches or occlusion.
        if np.abs(np.diff(block[:,[5,11]],axis=0)).max()>59: continue
        if np.ptp(block[:,9])<32 or np.ptp(block[:,15])<32: continue
        yield first,np.array(marks)-first,block,fps


def action(name,start,end):
    path='hurdle/race' if name=='hurdle' else 'agility/'+name
    d=np.load(SOURCE/(path+'.npz'))
    keep=(d['ids']>=start)&(d['ids']<=end)
    p=d['xyz'][0,keep].astype(float)
    obs=d['observed'][0,keep]
    projection=p@d['K'].T
    ok=(obs[:,:,2]>.38)&(norm(projection[:,:,:2]/projection[:,:,2:]-obs[:,:,:2])<d['boxes'][keep,0,2:]*.17)
    assert np.array_equal(d['ids'][keep],np.arange(start,end+1))
    # Camera axes x-right, y-down, z-away. The hip axis follows the
    # changing athlete, preserving the relative roll/yaw of shoulders.
    across=p[:,72]-p[:,67]
    across[:,1]=0
    across=across/norm(across)[:,None]
    up=np.array([0,-1,0])
    forward=np.cross(up,across)
    def axes(vec):
        return (vec*forward).sum(1),(vec*across).sum(1),vec@up
    def good(*ids):
        return ok[:,ids].all(1)
    def clean(v,q,lo,hi):
        # Unobserved SOMA joints can still be model-fitted inside the chain.
        # Never backfill a missing angle with zeros or camera-space positions.
        if q.sum()<3: q=np.ones(len(v),bool)
        return filled(np.clip(v,lo,hi),q,lo,hi)
    t,s,h=axes((p[:,12]+p[:,40])*.5-p[:,0])
    a,b,c=axes(p[:,40]-p[:,12])
    n,_,z=axes(p[:,7]-p[:,4])
    body=good(12,40)
    out=[clean(atan(t,h),body,-32,96), clean(atan(s,h),body,-45,45),
         clean(atan(-a,b),body,-55,55),clean(atan(n,z)-atan(t,h),good(4,7),-46,46)]
    for sign,leg,arm in [(-1,67,12),(1,72,40)]:
        thigh=p[:,leg+1]-p[:,leg]
        calf=p[:,leg+2]-p[:,leg+1]
        f,l,v=axes(thigh)
        toe,_,rise=axes(p[:,leg+4]-p[:,leg+2])
        knee=good(leg,leg+1,leg+2)
        out.extend([clean(atan(f,-v),knee,-88,146),
                    clean(bend(thigh,calf),knee,4,153),
                    clean(atan(l*sign,np.hypot(f,v)),knee,-16,58),
                    clean(atan(rise,toe)+30,good(leg+2,leg+4),-120,22)])
        biceps=p[:,arm+1]-p[:,arm]
        fore=p[:,arm+2]-p[:,arm+1]
        f,l,v=axes(biceps)
        hand=good(arm,arm+1,arm+2)
        out.extend([clean(atan(f,-v),hand,-90,165),
                    clean(atan(l*sign,np.hypot(f,v)),hand,4,82),
                    clean(bend(biceps,fore),hand,5,146)])
    return np.column_stack(out),float(ok[:,[12,13,14,40,41,42,67,68,69,71,72,73,74,76]].mean())


def generate():
    report={'dash':[], 'moves':[]}
    lines=['// Generated by tools/motion/field_sequences.py. Raw clocks at 29.97 or 25 fps.',
           '// Hurdle input: FISUTV, 100 metres hurdles, Kazan 2013, CC BY 3.0.',
           '// Sources, measurements and adaptations: Training/references/hurdle/README.md.',
           '#pragma once','namespace FieldSequence {']
    def emit(name,rows):
        assert np.isfinite(rows).all()
        lines.append(f'inline constexpr float {name}[{len(rows)}][{rows.shape[1]}]={{')
        lines.extend('    {'+','.join(f'{v:.3f}f' for v in row)+'},' for row in rows)
        lines.append('};')
    takes=[]
    with tempfile.TemporaryDirectory() as folder:
        tmp=Path(folder)
        unpack(LAB/'Tracking.zip',tmp)
        for shot in sorted((tmp/'raw').glob('dash-*')):
            key=int(shot.name.split('-')[1])
            if key>=RESERVE:continue
            for first,marks,poses,hz in sprints(shot,tmp/'feet'/shot.name):
                idx=len(takes)
                emit('Run'+str(idx),poses)
                begin=key+first
                report['dash'].append(dict(take=key,first=begin,count=len(poses),fps=hz,
                    supportFrames=(marks+begin).round(3).tolist(),angle='side',source='Tracking.zip'))
                period=np.median(np.diff(marks))/hz
                marks_text=','.join(f'{v:.4f}f' for v in marks)
                takes.append(f'    {{{key},{begin},{len(marks)-1},{period:.5f}f,{{{marks_text}}},Run{idx}}},')
    assert len(takes)>=6
    lines += ['struct Track { int id,start,cycles; float period,marks[16]; const float (*poses)[17]; };',
              'inline constexpr Track Runs[]={',*takes,'};']
    actions=[('left',47577,47597),('right',8661,8682),('retreat',55922,55953),
             ('brake',32850,32874),('plant',33084,33107),('layout',4217,4234),('hurdle',233,245)]
    for i,(name,start,end) in enumerate(actions):
        rows,valid=action(name,start,end)
        report['moves'].append(dict(take=-i-2,first=start,count=len(rows),fps=25 if name=='hurdle' else 30/1.001,
            source=name,measuredFraction=round(valid,4)))
        emit(name.title(),rows)
    lines+=['}']
    (GAME/'FieldSequenceData.h').write_text('\n'.join(lines)+'\n')
    (LAB/'FieldSequences.json').write_text(json.dumps(report,indent=2)+'\n')
    print(len(takes),'sequences,',sum(len(x['supportFrames'])-1 for x in report['dash']),'strides')
    print([(x['take'],x['first'],x['count']) for x in report['dash']])
    print([(x['source'],x['measuredFraction']) for x in report['moves']])


if __name__=='__main__': generate()
