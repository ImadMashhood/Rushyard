"""Probe three simultaneous SOMA bodies with the live contact packet."""
import numpy as np
from scipy.spatial.transform import Rotation as Rot
from contact import Pair, HEADER, WIDTH
from triple import EXTRA, FRAME, TRIPLE
from field import engine


def impact(heading=0):
    q=np.zeros(FRAME,dtype='<f4')
    q[0]=3
    q[8:10]=1/60,1
    q[12]=TRIPLE|4|256|4096
    seed=np.zeros((2,3,WIDTH))
    yaw=Rot.from_euler('z',heading)
    for j,(xyz,velocity,angle) in enumerate([
            ([0,0,1.05],-4.5,[0,.17,0]),
            ([.53,-.36,1.05],-4.3,[np.pi,.55,0]),
            ([-1.,.22,.24],6.,[0,-1.4,.1])]):
        root=yaw.apply(xyz)
        seed[:,j,:3]=root
        seed[0,j,0]-=.02
        R=yaw*Rot.from_euler('ZYX',angle)
        seed[:,j,3:]=np.tile(R.as_quat(),21)
        start=(4+2*j) if j<2 else EXTRA
        q[start:start+2]=yaw.apply([velocity,0,0])[:2]
    q[HEADER:EXTRA]=seed[:,:2].ravel()
    q[EXTRA+2:]=seed[:,2].ravel()
    return q


def review():
    sim=Pair(engine(False))
    for angle in (0,1.2):
        q=impact(angle)
        xyz=[]
        for frame in range(1,421):
            out=sim.packet(q.tobytes())
            assert len(out)==272 and out[0]==frame and np.isfinite(out).all()
            bodies=np.r_[out[6:180],out[185:]].reshape(3,WIDTH)
            xyz.append(bodies[:,:3])
            if frame in (1,10,20,30,60,100,180,240,340,420):
                print('trio',frame,'calls',sim.triple.calls,'down',sim.triple.downed,'height',bodies[:,2].round(2),'contacts',out[5])
            q[0]=4
            q[1]=frame+1
        xyz=np.asarray(xyz)
        assert np.all(sim.triple.downed<90)
        assert np.all(sim.triple.calls>0)
        assert np.max(xyz[:,:,2])<3.
        assert np.max(np.linalg.norm(np.diff(xyz,axis=0),axis=2))<.25
        assert out[5]>0 and out[180]==1
        assert np.all(xyz[-1,:,2]>.72)
    print('Triple contact tests passed')


if __name__=='__main__':
    review()
