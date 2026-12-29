"""Regression checks for the live contact worker and packaged 1v1."""
import os
import re
import sys
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import numpy as np
import mujoco as mj
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from single import Single
from check_steering import simulate


def collisions():
    s=Single(None,match=True)
    m,d=s.m,s.d
    for actor in (0,1):
        for target,expected in ((10,2),(17,1)):
            for speed in (8.,2.,-8.):
                mj.mj_resetData(m,d)
                d.qpos[2]=1
                d.qpos[62:66]=[0,0,0,1]
                mj.mj_forward(m,d)
                knee=41+53*actor
                trunk=target+53*(1-actor)
                delta=np.array([.24,0,.12] if target==10 else [.145,0,.07])
                if not actor: delta[0]*=-1
                d.qpos[59*actor:59*actor+3]+=d.xpos[trunk]-d.xpos[knee]+delta
                d.qvel[58*actor]=speed*(1-2*actor)
                mj.mj_forward(m,d)
                hits=[s.impact(a,b,p) for a,b,p in s.touches() if trunk in (a,b)]
                assert hits and (expected in hits)==(speed>5.5), (actor,target,hits)
    mj.mj_resetData(m,d)
    d.qpos[2]=1
    mj.mj_forward(m,d)
    s.hand_only=True
    s.lean=0
    s.last_touch=0
    s.record_contact(10,53+27,d.xpos[10])
    s.tick=5
    assert not s.glove_escape()
    s.tick=6
    assert s.glove_escape()
    s.downed[0]=4
    assert not s.glove_escape()
    s.downed[0]=999
    s.record_contact(10,53+24,d.xpos[10])
    s.record_contact(10,53+37,d.xpos[10])
    assert not s.glove_escape()
    mj.mj_resetData(m,d)
    d.qpos[2]=d.qpos[61]=1
    d.qpos[59]=.34
    d.qpos[62:66]=[0,0,0,1]
    mj.mj_forward(m,d)
    assert s.masks()
    d.qpos[62:66]=[1,0,0,0]
    mj.mj_forward(m,d)
    assert not s.masks()
    for actor in (0,1):
        for index,sign,bone in ((39,1,9),(47,-1,8),(22,1,5),(32,-1,4)):
            q=7+59*actor+index
            d.qpos[q]=1.7*sign
            assert not s.bent_joint()
            d.qpos[q]=-.17*sign
            assert s.bent_joint()==100*(1+actor)+bone
            d.qpos[q]=0
    print('Both sides passed knee speed, direction, mask orientation and joint checks',flush=True)


def recovery():
    from air_read import RotationRead
    from landing import Landing
    s=Single(None,match=True)
    d=s.d
    d.qpos[2]=1.5
    mj.mj_forward(s.m,d)
    read=RotationRead(d,0)
    cues=[]
    # Synthetic rotations test classification, not whether a policy can
    # complete a flip on its own under arbitrary collision forces.
    for a in np.linspace(0,2*np.pi,31):
        d.qpos[3:7]=[np.cos(a/2),0,np.sin(a/2),0]
        d.qpos[2]=1.05+.89*np.sin(a/2)
        d.qvel[2]=5.6*np.cos(a/2)
        mj.mj_forward(s.m,d)
        cues.append(read.update(d,True,False,False))
    d.qvel[2]=0
    cues.extend(read.update(d,True,True,False) for _ in range(3))
    assert 8 in cues and cues[-1]==9 and 9 not in cues[:-1]
    land=Landing(s)
    land.clear=[14,14]
    land.first_up=1
    for k in (0,1):
        s.heavy=0
        normal=next(i for i in range(250) if land.can_rise(s,k,i))
        s.heavy=1<<k
        heavy=next(i for i in range(250) if land.can_rise(s,k,i))
        assert heavy==2*normal
    print('Rotation detection, foot support and doubled recovery passed',flush=True)


def run(n):
    _,log=simulate(n,'-YardWindowTest','-nullrhi',f'-DuelTest={n}','-DodgeRoll=1')
    assert ('race=1' in log)==(n in (32,33))
    if n in (32,33):
        assert f'Showdown winner={33-n}' in log
        assert log.count('DuelResult result=1 ')==1 and 'DuelResult result=5 ' not in log
    if n==32:
        hit=re.search(r'KickContact frame=(\d+) gap=([.\d]+) tick=1 blend=1.00/1.00',log)
        assert hit and float(hit[2])<=22
        assert f'OnePose frame={hit[1]} tick=1 ' in log
    if n in (34,40):
        assert 'DuelMove actor=' not in log and 'DuelResult result=1 ' in log
        assert re.search(r'grip=[1-9]',log)
    if n==35:
        assert log.count('DodgeRoll frame=')==1 and 'roll=1 show=1' in log and 'OneHit tick=' not in log
        _,quiet=simulate('quiet','-YardWindowTest','-nullrhi','-DuelTest=35','-DodgeRoll=2')
        assert quiet.count('DodgeRoll frame=')==1 and 'roll=2 show=0' in quiet
        assert 'Impact camera' not in quiet and 'HitStick trigger' not in quiet
    if n in (31,37):
        assert 'DuelMove actor=1 kind=6' in log
        # The test requests the hurdle after 18 steps at 22 units per second squared.
        launch=1.25*(6.1+.33*(18*22/60))
        assert f'speed={launch:.2f} boost=1' in log
        if n==37:
            assert 'eligible=0' in log and 'OneHit tick=' not in log
            assert 177<max(map(float,re.findall(r'z2=([.\d]+)',log)))<179
    if n==33:
        assert 'Spinebuster release' in log
        worker=Path(log.splitlines()[0].split()[-1]).read_text()
        assert re.search(r'down \[999\s+[1-9]\]',worker)
        assert 'rise [-1, -1]' in worker and 'DuelRejoin' not in log
        injury=re.search(r'DuelInjury actor=10 frame=(\d+)',log)
        assert injury and f'GoalPlane frame={injury[1]} ' in log
        assert not re.search(r'rise \[-1, [0-9]',worker)
    if n in (41,42):
        assert 'CarrierDive stretch=1' in log and 'BallReach' in log
        live,hip=map(float,re.search(r'GoalPlane frame=\d+ live=([.\d]+) hip=([.\d]+)',log).groups())
        assert hip<6000 and (live>=6000)==(n==41)
        assert ('DuelResult result=5 ' if n==41 else 'DuelResult result=1 ') in log
    if n==43:
        assert 'CarrierDive stretch=0' in log and 'OneHit tick=1 ' in log
    if n==44:
        assert 'DuelMove actor=0 kind=6' in log and 'DuelResult result=1 ' in log
    if n in (31,35,37,39):
        worker=Path(log.splitlines()[0].split()[-1]).read_text()
        assert 'AirControl' in worker
    print('Drill',n,'passed',flush=True)


if __name__=='__main__':
    collisions()
    recovery()
    if '--solver-only' not in sys.argv:
        os.environ['RUSH_WRAP_AUDIT']='1'
        with ThreadPoolExecutor(2) as pool:
            list(pool.map(run,range(31,45)))
