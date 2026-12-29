"""Read the final, per-frame Unreal captures, including post-IK feet.

Run from the project root. Supply the Saved/Film folder or Film Room clips
directory as argument. Report low-toe travel separately from measured stance.
A low point alone cannot establish that force was applied to the ground.
"""
import argparse
import array
import itertools
import json
import math
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def read(folder, number, check=False):
    p = folder / f'{number-1:03}.bin'
    if not p.exists(): p = folder / f'RY{number:03}.bin'
    values = array.array('f', p.read_bytes())
    length = {**dict.fromkeys(range(1,6),432),**dict.fromkeys(range(6,12),156),148:510}[number]
    if number == 11 and len(values)%371 == 0:
        # The full solver-led rise takes longer than the fallback on systems
        # where the physics worker is unavailable.
        length=len(values)//371
        assert length>=156
    stride=len(values)//length
    assert stride*length == len(values) and stride in (154,371)
    assert all(math.isfinite(n) for n in values)
    if number==11 and stride==371:
        def angle(i, j):
            pos=i*stride + (1+j)*7 + 3
            q=values[pos:pos+4]
            p=values[pos-stride:pos-stride+4]
            dot=abs(sum(a*b for a,b in zip(q,p)))
            return 2*math.degrees(math.acos(min(1,dot)))
        peak=max((angle(i,j),i,j) for i in range(50,length) for j in range(5,13))
        print('  dive peak arm rotation %.1f° at frame %d, joint %d'%peak)
        if check and peak[0]>65:
            raise ValueError('RY011 discontinuous arm rotation during dive or recovery')
    poses=[]
    tags=[]
    for i in range(0,len(values),stride):
        poses.append([tuple(values[j:j+3]) for j in range(i+7,i+154,7)])
        tags.append(values[i+364:i+371] if stride==371 else None)
    return poses,tags


def travel(points):
    # Furthest distance from the first position, not just last frame.
    return max(100*math.dist(points[0][:2],p[:2]) for p in points)


def audit(n, tags, loads):
    """Check the sources used by the solver rather than a catalog entry."""
    bank = json.loads((ROOT/'art/MotionLab/FieldSequences.json').read_text())
    entries = {row['take']: row for rows in [bank['dash'], bank['moves']] for row in rows}
    used = {}
    for t in tags:
        if t is None:
            raise ValueError('Expected instrumented captures. Use a rebuilt game for --check.')
        take, frame, weight = t[3:6]
        if take == -1 or weight < .01:
            continue
        row = entries[take]
        if not row['first'] <= frame < row['first'] + row['count']:
            raise ValueError(f'RY{n:03} frame {frame} outside source {take}')
        used.setdefault(take,set()).add(frame)
    if n == 2 and sum(len(x) >= 12 for i,x in used.items() if i>0) < 3:
        raise ValueError('RY002 should show consecutive frames from multiple sprint takes')
    needed = {6: -2, 7: -3, 8: -4, 10: -8, 11: -7, 148: -2}.get(n)
    if needed and len(used.get(needed, set())) < 8:
        raise ValueError(f'RY{n:03} lost source {needed} or sampled too few frames')
    if n in [2,6,7,8,9,10,148] and (len(loads)<2 or max(loads)>5):
        raise ValueError(f'RY{n:03} lost support or tagged toe travel exceeded 5 cm')


def root_report(poses, tags, n, check):
    root = [p[0] for p in poses]
    peak = max(math.dist(a,b)*60 for a,b in zip(root,root[1:]))
    if check and peak > 12:
        raise ValueError(f'RY{n:03} pelvis discontinuity ({peak:.1f} m/s)')
    if n in [6,7,8,9]:
        entry = max(math.dist(poses[i][j],poses[i+1][j])*60
                    for i in range(41,48) for j in [19,20])
        print(f'  peak pelvis {peak:.2f} m/s, pivot entry toe {entry:.2f} m/s')
        if check and entry>24:
            raise ValueError(f'RY{n:03} discontinuous foot placement on pivot entry')
    if n == 11:
        sim = [i for i,t in enumerate(tags) if t and t[0]>.5]
        active = f'{min(sim)}–{max(sim)}' if sim else 'none'
        z = [p[2] for p in root]
        recoil = max(p[0] for p in root)-root[-1][0]
        print(f'  physics frames {active}, peak pelvis {peak:.2f} m/s, '
              f'low {min(z):.2f} m, end {z[-1]:.2f} m, retreat {recoil:.2f} m')
        if check and (min(z)>.48 or min(z)<.06 or z[-1]<.72):
            raise ValueError('RY011 did not complete its dive and rise')


def assess(folder, n, verbose=False, check=False):
    poses,tags=read(folder,n,check)
    span=range(42,93) if n in range(6,11) else range(240,282) if n==148 else range(len(poses))
    lows=[]
    loads=[]
    for k in range(2):
        for loaded in [False,True]:
            def active(i):
                return tags[i] and tags[i][1+k]>.5 if loaded else poses[i][19+k][2]<.055
            for on,group in itertools.groupby(span,active):
                frames=list(group)
                if not on or len(frames)<3: continue
                points=[poses[i][19+k] for i in frames]
                delta=travel(points)
                if verbose:print('loaded' if loaded else 'low',k,frames[0],frames[-1],round(delta,2))
                (loads if loaded else lows).append(delta)
    peak=max(lows,default=0.)
    load=max(loads,default=0.)
    takes=sorted(set(int(t[3]) for t in tags if t is not None and t[3]!=-1))
    print(f'RY{n:03}: nearest turf {peak:5.1f} cm / {len(lows):2} windows, tagged stance {load:5.1f} cm / {len(loads):2} windows, sources {takes}')
    if n==2:
        def relative(pose):
            return [tuple(y-x for x,y in zip(pose[0],p)) for p in pose[1:]]
        diff=[math.dist(a,b) for i in range(95,len(poses)-25)
              for a,b in zip(relative(poses[i]),relative(poses[i+25]))]
        print('25-frame average position change from 95 at fixed lag %.2f cm'%(sum(diff)*100/len(diff)))
    root_report(poses,tags,n,check)
    if check: audit(n,tags,loads)
    return peak,load


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder',nargs='?',type=Path,default=ROOT/'docs/film-room/clips')
    parser.add_argument('--clips',type=int,nargs='+',default=range(1,12))
    parser.add_argument('--verbose',action='store_true')
    parser.add_argument('--check',action='store_true',help='fail on missing sources, bad frame IDs and major stance drift')
    args=parser.parse_args()
    for number in args.clips:assess(args.folder,number,args.verbose,args.check)
