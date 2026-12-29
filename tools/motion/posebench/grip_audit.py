"""Inspect the final Unreal -FilmCatches transforms, in metres.

The short and long radii below come from the brown panel vertices in
Content/Data/ball.bin after the game's .805 world scale. The sign measures
whether a *joint centre* is inside a fitted ellipsoid. This is deliberately
not a claim about collision of the skinned hand, laces or fingertip mesh.
"""
import argparse
import json
from pathlib import Path
import numpy as np

CONTACT=37
STRIDE=371
CLIPS=set(range(1000,1024))


def stats(directory):
    ids={int(f.stem) for f in Path(directory).glob('1???.bin') if f.stem.isdigit()} & CLIPS
    samples=[]
    known_miss=[]
    lift=[]
    grounded=[]
    for clip in sorted(ids):
        stem=Path(directory)/str(clip)
        label=stem.with_suffix('.txt').read_text().split('\t')[1]
        if label=='Miss':
            known_miss.append(clip)
            continue
        data=np.fromfile(stem.with_suffix('.bin'),'<f4')
        if data.size!=82*STRIDE or not np.isfinite(data).all():
            raise ValueError(f'{clip} has invalid frame data')
        samples.append(data.reshape(82,STRIDE))
        pelvis=samples[-1][:,7+2]
        peak=float(pelvis[CONTACT]-np.median(pelvis[:12]))
        (lift if (clip-1000)%3==2 else grounded).append(peak)
    if not samples:
        raise ValueError('No receiver clips found')
    joints=np.stack(samples)[:,:,:364].reshape(-1,82,52,7)
    ball=joints[:,:,0]
    x,y,z,w=np.moveaxis(ball[:,:,3:],-1,0)
    forward=np.stack([1-2*(y*y+z*z),2*(x*y+w*z),2*(x*z-w*y)],-1)
    if np.max(abs(np.linalg.norm(forward,axis=-1)-1))>.0001:
        raise ValueError('Non-unit ball quaternion')
    dots=(forward[:,1:]*forward[:,:-1]).sum(-1)
    # Treat the two points of the ball as interchangeable.
    turn=np.degrees(np.arccos(np.minimum(1,abs(dots))))
    disp=(joints[:,:,22:,:3]-ball[:,:,None,:3])*100
    radii=np.linalg.norm(disp,axis=-1)
    cos2=np.square((disp*forward[:,:,None,:]).sum(-1)/np.maximum(.00001,radii))
    radial_gap=radii-1/np.sqrt(cos2/15.62**2+(1-cos2)/8.85**2)
    nearest=radial_gap.min(-1)
    c=CONTACT
    return dict(total=len(ids), missing=sorted(CLIPS-ids), miss=known_miss,
        evaluated=len(samples), jump_count=len(lift),ground_count=len(grounded),
        jump_rise_at_contact_m=[round(v,3) for v in lift],
        grounded_rise_at_contact_m=[round(v,3) for v in grounded],
        deepest_finger_contact_cm=round(float(nearest[:,c].min()),3),
        deepest_finger_gap_cm_after_contact=round(float(nearest[:,c+1:].min()),3),
        fifth_percentile_finger_gap_cm_after_contact=round(float(np.percentile(nearest[:,c+1:],5)),3),
        median_min_finger_gap_cm_at_contact=round(float(np.median(nearest[:,c])),3),
        median_min_finger_gap_cm_after_contact=round(float(np.median(nearest[:,c+1:])),3),
        shots_with_axis_change_over_45_deg_at_contact=int((turn[:,c-1]>45).sum()),
        shots_with_axis_change_over_45_deg_after_contact=int((turn[:,c:].max(-1)>45).sum()),
        largest_axis_change_at_contact=round(float(turn[:,c-1].max()),2),
        largest_axis_change_after_contact=round(float(turn[:,c:].max()),2))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('film',type=Path,help='Saved/Film directory')
    p.add_argument('--require-complete',action='store_true')
    p.add_argument('--check-poses',action='store_true',help='Check the controlled 24-pass catch grid')
    args=p.parse_args()
    result=stats(args.film)
    print(json.dumps(result,indent=2))
    if args.require_complete and result['missing']:
        raise SystemExit('Incomplete receiver export')
    if args.check_poses:
        if result['jump_count']!=8 or result['ground_count']!=16:
            raise SystemExit('Expected 8 jumping and 16 grounded catches')
        if min(result['jump_rise_at_contact_m'])<.10 or max(result['grounded_rise_at_contact_m'])>.09:
            raise SystemExit('Catch heights do not separate jumps from grounded catches')
        if (result['deepest_finger_contact_cm']<-.25 or
                result['deepest_finger_gap_cm_after_contact']<-1.2 or
                result['fifth_percentile_finger_gap_cm_after_contact']<-.5):
            raise SystemExit('Check finger overlap during the gather and tuck')
        if max(result['largest_axis_change_at_contact'], result['largest_axis_change_after_contact'])>45:
            raise SystemExit('Ball axis snapped during the catch')
