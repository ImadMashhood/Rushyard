"""Use the actual tracker, verify passive motor forces and reactivation."""
import sys
import numpy as np
import mujoco as mj
from contact import Pair, WIDTH
from field import engine


def verify(pair, stops):
    poses=np.zeros((2,2,WIDTH))
    poses[...,2]=1.02
    poses[:,1,0]=.92
    poses[...,6::4]=1.
    poses[:,1,6::4]=0.
    poses[:,1,5::4]=1.
    pair.reset(poses,np.array([[9.,0.],[-9.,0.]]),1/60,False,np.array([1.,0.]))
    assert not pair.disabled.any()
    assert np.array_equal(pair.m.dof_damping,pair.damping)
    pair.ko = stops[0]<stops[1]
    stop=np.array(stops)
    initial=None
    for tick in range(76):
        result=pair.advance(tick,stop)
        assert np.isfinite(result).all()
        mj.mj_forward(pair.m,pair.d)
        force=np.abs(pair.d.actuator_force.reshape(2,52)).max(axis=1)
        assert (pair.disabled==(tick>=stop)).all()
        for i in np.flatnonzero(pair.disabled):
            if pair.ko and i==0:
                assert force[i]==0
            elif tick>stop[i]:
                assert np.all(pair.m.actuator_gainprm[52*i:52*i+52,0]>0)
                assert np.all(pair.m.actuator_gainprm[52*i:52*i+52,0]<pair.gain[52*i:52*i+52,0])
        assert (force[~pair.disabled]>0).all()
        if tick==max(stops):
            initial=pair.d.qpos.copy()
        if pair.disabled.all():
            assert not np.any(pair.d.xfrc_applied)
    assert pair.contacts>0
    assert np.linalg.norm(pair.d.qpos-initial)>.1
    assert (pair.calls==(stop+1)//2).all()
    print('Motor cutoff at',stops,'policy calls',pair.calls.tolist(),
          'settled max forces',force.tolist(),'contact samples',pair.contacts)


if __name__=='__main__':
    sim=Pair(engine('--cpu' not in sys.argv))
    verify(sim,[5,14])
    verify(sim,[23,23])
