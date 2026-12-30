"""Run with the field venv. A shoulder-only strike must reach the skeleton."""
import numpy as np
import mujoco as mj
from single import Single, HEADER, WIDTH
from contact import Pair, coordinates
from field import engine
from test_coverage_pressure import poses
from test_triple import impact


def isolated(side,film=None):
    sim=Single(None,match=True)
    m,d=sim.m,sim.d
    stance=poses(.14,.14)[1]
    # Both players above the turf to isolate inter-player impulse.
    stance[:,2]+=.25
    stance[1,1]=side*.59
    stance[1,2]-=.09
    d.qpos[:]=coordinates(stance,sim.limits).ravel()
    d.qvel[58:61]=[-5,-5*side,3]
    mj.mj_forward(m,d)
    if film is not None:
        sim.tick=sim.contacts=0
        sim.calls=np.zeros(2)
        first=sim.snapshot()[6:].copy()
        for frame in range(-24,0):
            pose=first.copy()
            pose[WIDTH:WIDTH+3]+=d.qvel[58:61]*frame/240.
            np.concatenate((pose,sim.equipment.impulse.ravel())).tofile(film)
    initial=d.xpos[[33,23],2].copy()
    assert sum(min(sim.owner[c.geom])>=0 and sim.owner[c.geom[0]]!=sim.owner[c.geom[1]]
               for c in d.contact)==1
    for c in d.contact:
        if sim.owner[c.geom[0]]!=sim.owner[c.geom[1]]:
            assert all('Arch_kit' in m.geom(i).name for i in c.geom)
    for _ in range(8):
        mj.mj_step(m,d)
        sim.equipment.sample(m,d)
    k=int(side<0)
    loads=sim.equipment.impulse
    lift=d.xpos[[33,23],2]-initial
    print('Arch',k,'lift cm',lift*100,'impulse',loads[0,k])
    assert lift[k]>.006 and lift[k]>lift[1-k]+.007
    assert loads[0,k,2]>1 and not np.any(loads[0,[1-k,2]])
    assert np.isfinite(d.qvel).all()
    if film is not None:
        # Export 240 Hz samples of the actual contact, retaining the sum of
        # each eight-substep impulse in one 60 Hz gameplay packet.
        mj.mj_resetData(m,d)
        d.qpos[:]=coordinates(stance,sim.limits).ravel()
        d.qvel[58:61]=[-5,-5*side,3]
        for tick in range(22):
            samples=[]
            sim.equipment.impulse.fill(0)
            for j in range(8):
                mj.mj_step(m,d)
                sim.equipment.sample(m,d)
                if j%2: samples.append(sim.snapshot()[6:])
            for i,sample in enumerate(samples):
                np.concatenate((sample,sim.equipment.impulse.ravel()*(i==0))).tofile(film)


def protocol():
    pair=Pair(engine(False))
    cmd=np.zeros(HEADER+4*WIDTH,dtype='<f4')
    cmd[0],cmd[8],cmd[9],cmd[12]=3,1/60,2,256
    cmd[4:8]=[4,0,-6,0]
    cmd[HEADER:]=poses(1.5,1.4).ravel()
    assert len(pair.packet(cmd.tobytes()))==185
    cmd[HEADER:]=poses(.45,.30).ravel()
    loads=[]
    for n in range(12):
        reply=pair.packet(cmd.tobytes())
        assert len(reply)==203 and np.isfinite(reply).all() and reply.dtype==np.float32
        loads.append(reply[185:].reshape(2,3,3))
        cmd[:2]=4,n+2
    print('Pair peak N s',np.linalg.norm(loads,axis=-1).max(axis=0))
    assert np.abs(loads).max()>2
    solver=pair.singles[True]
    # The other player's collider and the next play must be unaffected.
    shell=solver.m.geom('p0_Head_kit')
    other=solver.m.geom('p1_Head_kit')
    size=other.size.copy()
    cmd[9]=2+2
    pair.packet(cmd.tobytes())
    assert np.all(shell.size<size) and np.array_equal(other.size,size)
    cmd[9]=2
    cmd[1]+=1
    pair.packet(cmd.tobytes())
    assert np.array_equal(shell.size,size)
    cmd=impact()
    cmd[9]=2
    reply=pair.packet(cmd.tobytes())
    assert len(reply)==299 and np.isfinite(reply).all() and reply.dtype==np.float32


if __name__=='__main__':
    import argparse
    parser=argparse.ArgumentParser()
    parser.add_argument('--film',type=argparse.FileType('wb'))
    isolated(1,parser.parse_args().film)
    isolated(-1)
    protocol()
