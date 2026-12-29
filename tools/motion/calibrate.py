"""Extract an ensemble stride from isolated side views. Never reuse one athlete's track.
Input is the parallel COCO-17 and Halpe-26 CSV trees. Projected angles are 2-D.
The authored phase envelope handles support, clearances and transfer to the rig.
"""
import json, csv, argparse
from pathlib import Path
import numpy as np

N = 48
phase = np.arange(N)/N

def load(p,n):
    return np.genfromtxt(p,skip_header=1,delimiter=',',usecols=(3,4,5)).reshape(-1,n,3)

def angles(v):
    return np.degrees(np.arctan2(v[:,0],v[:,1]))

def smooth(x,sigma=1.1):
    offsets = np.arange(-5,6)
    weights=np.exp(-.5*(offsets/sigma)**2)
    return np.average([np.roll(x,i,axis=0) for i in offsets],weights=weights,axis=0)

def collect(raw, feet, phase_samples=None):
    meta=json.loads((raw/'meta.json').read_text())
    fps=meta['fps']
    j=load(raw/'joints-corrected.csv',17)
    q=load(feet/'joints.csv',26)
    assert len(j)==len(q)==meta['frames']
    samples=[]
    # Use the midpoint of the hips as the moving origin. Scale by projected
    # torso length across the shot to suppress changes in zoom and pose.
    hip=j[:,11:13,:2].mean(1)
    trunk=j[:,5:7,:2].mean(1)-hip
    scale=50/np.nanmedian(np.linalg.norm(trunk,axis=1))
    lean=np.degrees(np.arctan2(trunk[:,0],-trunk[:,1]))
    for k in [0,1]:
        ankle=j[:,15+k,:2]
        rel=(ankle-hip)*scale
        x,y=rel.T
        top=j[:,5+k,:2]
        arm=j[:,7+k,:2]-top
        fore=j[:,9+k,:2]-j[:,7+k,:2]
        shoulder=angles(arm)
        elbow=(angles(fore)-shoulder+180)%360-180
        # The foot model can swap sides independently. Associate by the
        # closest ankle; retain all six original measurements for review.
        dist=np.linalg.norm(q[:,15:17,:2]-ankle[:,None,:],axis=2)
        idx=np.argmin(dist,axis=1)
        f=np.arange(len(j))
        heel=q[f,24+idx]
        toes=q[f,20+idx]
        little=q[f,22+idx]
        axis=(toes[:,:2]+little[:,:2])*.5-heel[:,:2]
        pitch=np.degrees(np.arctan2(-axis[:,1],axis[:,0]))
        pitch[(np.min(dist,axis=1)*scale>15)|(np.minimum.reduce([heel[:,2],toes[:,2],little[:,2]])<.40)|
              (np.linalg.norm(axis,axis=1)*scale<9)]=np.nan
        ok=np.min(j[:,[11,12,13+k,15+k],2],axis=1)>=.40
        # Groundward sweep across the pelvis is more stable than trying
        # to recover ground speed from a panning television camera.
        crosses=[]
        for i in range(8,len(x)-2):
            if x[i]>=0>x[i+1] and 8<x[i]-x[i+1]<73 and min(y[i:i+2])>65 and ok[i:i+2].all():
                crosses.append(i+x[i]/(x[i]-x[i+1]))
        for a,b in zip(crosses,crosses[1:]):
            dt=(b-a)/fps
            if not .345<dt<.57: continue
            t=(f-a)/(b-a)+.075
            use=(t>=0)&(t<1)
            if np.mean(ok[use])<.85 or np.max(np.abs(np.diff(x[use])))>78: continue
            if np.ptp(x[use])<65 or np.ptp(y[use])<32 or not 0<np.mean(lean[use])<35: continue
            channels=np.array([x,y,pitch,lean,shoulder,elbow]).T
            channels[np.min(j[:,[5+k,7+k,9+k],2],axis=1)<.40,4:]=np.nan
            channels[~ok,:]=np.nan
            channels[(shoulder < -100)|(shoulder>95),4:]=np.nan
            channels[(elbow < 5)|(elbow>160),5]=np.nan
            samples.append((dt,np.column_stack([t[use],channels[use]])))
            if phase_samples is not None:
                phase_samples.append((k, f[use], t[use], dt))
    return samples

def ensemble(all_cycles):
    rows=np.vstack([z for _,z in all_cycles])
    # A robust phase estimate across both legs, multiple strides and shots.
    out=[]
    for p in phase:
        sel=np.abs((rows[:,0]-p+.5)%1-.5)<.028
        out.append(np.nanmedian(rows[sel,1:],axis=0))
    raw=smooth(np.array(out))
    if not np.isfinite(raw).all(): raise ValueError('Insufficient phase coverage')
    x,y,toe,lean,shoulder,elbow=raw.T
    # Rescale the observed dorsiflexion for padded shoes. Constrain the
    # supported foot's x speed to -ground speed. Ballistic phase is free.
    def curve(values):
        return np.interp(phase,*zip(*values))
    support=curve([(0,1),(.145,1),(.29,0),(.861,0),(.99,1),(1,1)])
    target=np.where(phase>.5,1+0.073-phase,.073-phase)
    x=smooth((1-support)*x/440+support*target,.7)
    # Heel recovery trails the hips. Limit terminal extension before the
    # ankle sweeps under the pelvis. Preserve the support speed at contact.
    x-=curve([(0,.004),(.10,.004),(.2,0),(.35,.004),(.445,.008),(.52,.005),
              (.62,.003),(.82,0),(.90,.021),(.955,.015),(1,.004)])
    toe=np.clip(toe-np.mean(toe[1:6])*curve([(0,1),(.2,.65),(.36,.22),(.62,.22),(.81,1),(1,1)]),-132,13)
    toe*=curve([(0,0),(.105,0),(.235,1),(.81,1),(.99,0),(1,0)])
    # A slightly lowered hip in stance with two vertical pulses per stride.
    hip=98.2-2.9*np.cos((phase-.074)*4*np.pi)
    lift=np.clip(hip-11-y*(84/np.median(y[2:6])),0,70)
    lift*=curve([(0,0),(.115,0),(.23,1),(.79,1),(.99,0),(1,0)])
    lift=np.maximum(lift-curve([(0,0),(.12,0),(.23,3),(.40,2),(.60,1),(.74,6),(.9,4),(1,0)]),hip-8-np.sqrt(np.maximum(0,93.6**2-(x*440)**2)))
    # Keep the foot tucked through the recovery arc. Leave full support fixed.
    lift+=curve([(0,0),(.13,0),(.18,2),(.25,1),(.35,5),(.42,4),(.54,5),(.65,5),(.76,6),(.83,7),(.88,4),(.92,2),(.98,0),(1,0)])
    shoulder=np.clip(shoulder-curve([(0,0),(.18,4),(.34,5),(.52,0),(.65,2),(.76,6),(.87,2),(1,0)]),-83,67)
    lean=lean-1.6
    elbow=np.clip(elbow-11,27,124)
    lean=np.clip((lean+np.roll(lean,N//2))*.5,5,22)
    return raw,np.column_stack((phase,x,lift,toe,hip,lean,shoulder,elbow))

def build(args):
    stats=[]
    cycles=[]
    holdout=[]
    for path in sorted(args.raw.glob('dash-*')):
        if getattr(args, 'holdout_from', None) is not None and int(path.name.split('-')[1]) >= args.holdout_from:
            holdout.append(path.name)
            continue
        if not (args.feet/path.name/'meta.json').exists(): continue
        block=collect(path,args.feet/path.name)
        stats.append({'id':path.name,'usable_leg_cycles':len(block)})
        if block: cycles.extend(block)
    if sum(s['usable_leg_cycles']>0 for s in stats)<3: raise ValueError('Need multiple useful shots')
    raw,keys=ensemble(cycles)
    args.art.mkdir(exist_ok=True,parents=True)
    sec=float(np.median([x for x,_ in cycles]))
    np.savetxt(args.art/'sprint.csv',keys,delimiter=',',fmt='%.6f',header='phase,x,lift,toe,hip,lean,shoulder,elbow',comments='')
    np.savetxt(args.art/'observations.csv',np.column_stack([phase,raw]),delimiter=',',fmt='%.5f',
               header='phase,ankle_forward_cm,ankle_below_hip_cm,shoe_pitch_deg,trunk_lean_deg,shoulder_deg,elbow_deg',comments='')
    result=dict(median_stride_seconds=sec,cycles=len(cycles),included_windows=sum(s['usable_leg_cycles']>0 for s in stats),shots=stats)
    if getattr(args, 'holdout_from', None) is not None:
        if not holdout: raise ValueError('Requested holdout is empty')
        result.update(holdout_from=args.holdout_from, excluded_windows=holdout)
    (args.art/'calibration.json').write_text(json.dumps(result,indent=2)+'\n')
    print(sec,len(cycles),result['included_windows'])
    with args.header.open('w') as f:
        print('// Generated by tools/motion/calibrate.py from multiple side-on sprints.\n#pragma once\nnamespace StrideData\n{',file=f)
        print(f'inline constexpr float Seconds = {sec:.6f}f;',file=f)
        print('struct Sample { float X, Lift, Toe, Hip, Lean, Shoulder, Elbow; };\ninline constexpr Sample Curve[] = {',file=f)
        for row in keys:
            print('    {'+', '.join(f'{k:.6f}f' for k in row[1:])+'},',file=f)
        print('};\n}',file=f)

if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    for name in ['raw','feet']: ap.add_argument(name,type=Path)
    ap.add_argument('--art',type=Path,default=Path('art/MotionLab'))
    ap.add_argument('--header',type=Path,default=Path('Unreal/Rushyard/Source/Rushyard/StrideData.h'))
    ap.add_argument('--holdout-from', type=int, help='Exclude dash windows starting on or after this source frame')
    build(ap.parse_args())
