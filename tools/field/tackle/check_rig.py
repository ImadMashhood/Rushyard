"""Check the anatomical packet axes, uniform contacts and both pile orders."""
import sys
from pathlib import Path
import mujoco as mj
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from single import Single
from landing import Landing
from contact import coordinates

def axes():
    s=Single(None,match=True)
    m,d=s.m,s.d
    s.calls=[0,0]
    s.tick=s.contacts=0
    # Preserve all arm, hand, leg, ankle and toe axes through a packet
    # round trip. Spine2 and chest intentionally share one UE chest target.
    for j in range(16,52):
        mj.mj_resetData(m,d)
        angle=.25 if s.limits[j,1]>.25 else -.25
        d.qpos[7+j]=angle
        mj.mj_forward(m,d)
        pose=s.snapshot()[6:].reshape(2,-1)
        recovered=coordinates(pose,s.limits)
        np.testing.assert_allclose(recovered[0,7+j],angle,atol=.0001,err_msg=m.joint(j+1).name)
    print('36 limb axes round-tripped through the physical pose packet')

def pile(bottom):
    s=Single(None,match=True)
    m,d=s.m,s.d
    s.tick=180
    s.grips={}
    s.downed[:]=0
    land=Landing(s)
    # Stack horizontal players. Reproduce both load and intermittent
    # separation while the top player still covers the lower player.
    for i in range(2):
        d.qpos[59*i:59*i+7]=[0.,0.,.13 if i==bottom else .43,2**-.5,0,2**-.5,0]
    peak=0.
    for _ in range(20):
        mj.mj_step(m,d)
        land.check_pile(s)
        peak=max(peak,land.load[bottom])
        assert land.blocked[bottom] and not land.can_rise(s,bottom,s.tick)
    assert peak>45 and land.first_up==1-bottom
    assert land.can_rise(s,1-bottom,s.tick)
    # An injured player on top must roll off without standing first.
    s.injured=1<<(1-bottom)
    land.check_pile(s)
    assert land.first_up==bottom and not land.can_rise(s,1-bottom,250)
    land.roll_clear(s)
    assert np.linalg.norm(d.xfrc_applied[1+53*(1-bottom),:2])>0
    s.injured=0
    d.qpos[59*(1-bottom)]=2
    mj.mj_forward(m,d)
    s.downed[1-bottom]=999
    for _ in range(11):
        land.check_pile(s)
        assert not land.can_rise(s,bottom,180)
    land.check_pile(s)
    assert land.can_rise(s,bottom,180)
    print('Lower player',bottom,'waited until twelve clear frames')

if __name__=='__main__':
    axes()
    pile(0)
    pile(1)
