"""Bake seven-beat receiver tracks for the two-player drill.

Each row is one sequence, ordered by arrival: go, slant, out, dig,
post, corner, curl, drag, quick exchange, settled. Each beat names a
leg pose and upper-body pose in the project's existing hand library.
The fourth beat is hand contact. IK replaces the last few cm of reach.
"""
from pathlib import Path
import runpy

HERE = Path(__file__).resolve().parent
base = runpy.run_path(str(HERE / 'groups/catch.py'))
feet, poses = base['feet'], base['poses']
# Left/right mirroring is done at runtime and does not count as a clip.
# Three trajectory blocks per choice: lob, touch, bullet.
AGGRESSIVE = """
A/scan load/spring rise/sky top/high fly/face tap/pull plant/cover
B/run plant/aim rise/up fly/cross tap/basket plant/lock A/drive
a/check load/spring rise/check fly/snag fly/wide tap/lock drag/balance
b/scan plant/sky rise/aim top/wide fly/basket rise/cover load/lock
B/check A/sky load/spring fly/high top/face tap/pull A/carry
a/scan plant/check rise/sky top/snag fly/cross drag/cover tap/balance
plant/check load/spring rise/up top/high rise/pull load/cover set/lock
A/run b/scan plant/up fly/wide tap/pull B/carry a/drive
set/ready load/aim rise/up fly/face rise/pull plant/lock B/carry
set/sky load/spring rise/launch top/high fly/pull load/lock set/cover
A/run b/check rise/sky fly/basket tap/lock A/drive b/carry
B/pump plant/scan rise/aim fly/face tap/cross B/pull a/drive
A/scan load/aim rise/check fly/wide tap/basket drag/cover plant/lock
a/check B/scan plant/aim fly/cross rise/pull load/lock set/cover
B/run a/sky rise/up fly/high tap/face A/pull b/drive
A/check b/scan plant/spring fly/snag tap/wide drag/pull set/cover
plant/scan load/ready rise/aim top/face rise/pull set/lock plant/drive
B/run a/aim rise/open fly/wide float/basket B/lock a/carry
set/aim plant/spring rise/ready fly/chest tap/pull A/drive b/carry
set/check plant/ready load/spring rise/high tap/face plant/lock set/cover
B/check a/ready plant/aim fly/cross tap/pull B/drive a/carry
A/run b/aim plant/open rise/chest A/pull b/carry B/drive
a/scan B/check load/aim fly/wide drag/basket tap/lock set/cover
b/run A/ready plant/aim rise/face tap/pull plant/cover B/drive
a/check B/sky plant/ready fly/basket tap/lock A/carry b/drive
A/scan b/check load/spring rise/wide tap/cross drag/cover set/lock
plant/ready load/spring rise/aim fly/chest tap/lock plant/cover set/pull
A/pump b/scan plant/check float/wide B/basket a/drive A/carry
set/ready plant/aim rise/open tap/chest B/pull a/lock A/drive
set/aim load/spring rise/ready rise/face set/pull load/cover plant/lock
"""
POSSESSION = """
A/run b/scan B/sky rise/basket tap/pull plant/cover load/lock
B/pump a/aim plant/up rise/face set/pull load/cover plant/lock
A/check b/sky drag/up tap/wide drag/basket plant/lock load/cover
a/scan B/check plant/aim set/cross load/pull plant/cover set/lock
A/scan b/check load/sky rise/high tap/face plant/lock load/cover
B/check a/sky drag/scan tap/basket drag/cover load/lock plant/balance
plant/check set/ready load/up rise/face set/lock plant/cover load/pull
b/pump A/scan plant/sky tap/cross drag/basket load/cover set/lock
set/ready plant/aim set/sky rise/face set/pull load/lock plant/cover
set/scan set/up load/spring rise/high set/pull plant/lock load/cover
B/check a/scan A/ready plant/basket load/lock set/cover plant/lock
A/run b/aim plant/ready set/chest load/pull plant/lock load/cover
a/check B/ready tap/scan drag/wide plant/basket load/lock set/cover
B/scan a/aim plant/check load/cross plant/pull set/cover load/lock
A/sky b/scan B/check tap/basket drag/lock plant/cover set/lock
b/check A/sky plant/up drag/face tap/pull load/cover plant/balance
plant/scan set/aim load/ready set/chest load/lock set/cover set/lock
a/pump B/ready plant/open drag/cross load/basket plant/cover set/lock
set/check set/ready plant/aim load/chest set/pull plant/lock set/cover
set/ready load/aim set/up set/face load/pull set/lock plant/cover
A/run b/check B/scan plant/waist load/basket set/lock plant/cover
B/pump a/ready plant/aim load/chest plant/pull load/cover set/lock
a/check B/scan drag/aim tap/wide plant/basket load/cover set/lock
A/scan b/aim plant/open set/cross load/waist plant/lock load/cover
B/run a/sky A/check plant/basket set/lock load/cover set/pull
A/check b/scan tap/ready drag/basket plant/waist load/lock plant/cover
plant/aim set/ready load/aim load/waist set/pull set/cover plant/lock
a/run B/aim plant/ready drag/chest load/waist plant/pull load/cover
set/ready set/open plant/aim set/chest load/lock plant/cover set/lock
set/aim load/ready plant/aim load/chest set/lock load/cover set/ready
"""
RAC = """
A/run b/scan B/sky a/basket A/pull b/drive B/carry
B/pump a/aim A/up b/face B/lock a/carry A/drive
a/check A/scan b/up tap/wide drag/basket a/drive A/carry
B/scan a/check A/sky b/cross B/pull a/drive A/carry
a/pump A/scan b/sky rise/high B/face a/pull A/drive
b/check B/scan a/up tap/basket drag/lock b/drive B/carry
plant/check set/sky rise/aim tap/face B/pull a/drive A/carry
A/scan b/pump B/aim a/wide A/basket b/drive B/carry
set/ready plant/up rise/aim A/face b/pull B/carry a/drive
set/scan load/ready rise/up tap/high A/pull b/lock B/drive
A/scan b/check B/ready a/cross A/basket b/drive B/carry
B/run a/aim A/open b/chest B/pull a/drive A/carry
a/check A/ready b/scan B/wide tap/basket drag/carry A/drive
A/run b/check B/aim a/cross A/pull b/carry B/drive
B/scan a/sky A/check b/basket B/pull a/drive A/carry
b/run B/check a/aim A/wide drag/lock a/drive A/carry
set/check plant/ready set/aim A/chest b/lock B/drive a/carry
a/run A/aim b/open B/cross a/pull A/drive b/carry
set/ready plant/aim B/open a/chest A/pull b/drive B/carry
set/scan load/aim plant/up tap/face B/lock a/carry A/drive
B/run a/scan A/check b/basket B/waist a/drive A/carry
A/pump b/ready B/aim a/chest A/pull b/drive B/carry
a/scan A/check b/ready drag/wide tap/basket a/drive A/carry
b/scan B/aim a/open A/cross b/lock B/drive a/carry
A/run b/check B/sky a/basket A/waist b/carry B/drive
B/check a/scan A/aim tap/wide drag/pull a/carry A/drive
plant/check load/ready set/aim B/waist a/lock A/drive b/carry
B/run a/ready A/open b/chest B/waist a/carry A/drive
set/ready plant/aim A/open b/chest B/pull a/drive A/carry
set/aim set/ready plant/open A/waist b/pull B/lock a/drive
"""
def sample(beat):
    leg,arm = beat.split('/')
    z,lt,lk,rt,rk,lf,rf,ls,rs=feet[leg]
    upper=poses[arm]
    body=[round((z-.89)*100)] + [upper.get(k,0) for k in ('lean','twist','side','nod')]
    return body+[lt,lk,lf,ls,rt,rk,rf,rs]+[upper[k] for k in 'la lw le lh ra rw re rh'.split()]

def generate():
    clips=[]
    rows=['// Generated by tools/motion/hand/catch_choices.py from the local receiving pose library.',
          '#pragma once','namespace RushCatch {','inline constexpr short Keys[90][7][21] = {']
    for label,section in [('Aggressive',AGGRESSIVE),('Possession',POSSESSION),('RAC',RAC)]:
        lines=section.strip().splitlines()
        assert len(lines)==30
        for n,line in enumerate(lines):
            keys=tuple(tuple(sample(beat)) for beat in line.split())
            assert len(keys)==7 and all(len(k)==21 for k in keys)
            clips.append(keys)
            rows.append('  { // %s %02d'%(label,n+1))
            rows.extend('    {'+','.join(map(str,key))+'},' for key in keys)
            rows.append('  },')
    assert len(set(clips))==90
    rows+=['};','}']
    (HERE.parents[2]/'Unreal/Rushyard/Source/Rushyard/CatchChoiceData.h').write_text('\n'.join(rows)+'\n')
if __name__=='__main__':
    generate()
