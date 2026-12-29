"""Exercise the real CPU policy on archived receiver entry poses.

This is a solver test, not a new animation capture. Feed a controlled hip
descent to isolate changes in entry speed, airtime and secondary support.
"""
from pathlib import Path
import base64
import json
import numpy as np
from contact import Pair, WIDTH, knee_pads
from field import world, engine

ROOT=Path(__file__).resolve().parents[2]


def test_secure_motion():
    sim=Pair(engine(False),world(2,knee_pads))
    library=(ROOT/'docs/receivers.html').read_text()
    clips=json.loads(library.split('const bank=',1)[1].split(';',1)[0])
    for number,rate,jump in ((121,0.,0.),(128,4.,0.),(134,7.8,.32),(175,8.,.12)):
        archive=np.frombuffer(base64.b64decode(clips[number-1]),'<i2').reshape(-1,163)
        entry=np.column_stack((archive[:,:3]/1000.,archive[:,75:159]/32000.))
        assert entry.shape[1]==WIDTH
        command=np.zeros(5+2*WIDTH,'<f4')
        command[0],command[2],command[3]=5,1/60,rate
        first_ground=None
        peak=0
        for tick in range(60):
            command[1]=tick
            frames=entry[[36+min(tick,40),37+min(tick,40)]].copy()
            times=np.maximum(0,np.array([tick-1,tick]))/60
            frames[:,0]=rate*.14*(1-np.exp(-5*times))
            frames[:,1]=0
            frames[:,2]=np.maximum(.32,1.+jump-4.9*times**2)
            command[5:]=frames.ravel()
            result=sim.secure(command)
            assert np.isfinite(result).all() and result[0]==tick and result[3]>0
            peak=max(peak,abs(sim.d.xfrc_applied[[41,49],2]).max())
            if tick==0:
                assert np.linalg.norm(sim.intent) >= rate*.44
                assert np.linalg.norm(sim.intent) <= rate*.79
            if result[1] and first_ground is None:first_ground=tick
            if first_ground is not None and tick>first_ground:
                assert np.all(sim.d.xfrc_applied[[41,49],2]==0)
        print(f'WR{number:03d} speed={rate:g} first ground={first_ground} peak assist={peak:g}')
        assert peak<=310 and first_ground is not None


if __name__=='__main__':
    test_secure_motion()
