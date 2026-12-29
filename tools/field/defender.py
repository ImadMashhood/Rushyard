"""Lightweight contact-only defender policy. +X forward, +Y to the player's left."""
from pathlib import Path
import numpy as np

ROOT=Path(__file__).resolve().parents[2]
RELEASE=ROOT/'Training/releases/tackle-01'
JOINTS=np.array([1,23,24,27,33,34,37,40,41,44,48,49,52])
RIGHT=np.array([1,2,3,7,8,9])
LEFT=np.array([4,5,6,10,11,12])


def unit(x):
    return x/max(1.e-6,np.linalg.norm(x))


def body_axes(p):
    up=unit(.5*(p[1]+p[4])-p[0])
    forward=unit(np.cross(p[4]-p[1],up))
    return np.column_stack([forward,np.cross(up,forward),up])


def observe(p,runner,age,vertical):
    """Mirror both sides to the right arm convention to share weights."""
    axes=body_axes(p)
    delta=(runner-p[0])@axes
    lean=np.arccos(np.clip(vertical@axes[:,2],-1,1))
    sides=[]
    for sign,ids in ((1,RIGHT),(-1,LEFT)):
        shoulder,elbow,wrist,hip,knee,ankle=p[ids]
        frame=axes*[1,sign,1]
        arm=unit(elbow-shoulder)@frame
        fore=unit(wrist-elbow)@frame
        bend=np.arccos(np.clip(unit(knee-hip)@unit(ankle-knee),-1,1))
        sides.append([min(age*3,1.),*np.clip(delta*[1,sign,1],-1,1),
                      lean,*arm,*fore,bend])
    return np.asarray(sides)


class Defender:
    def __init__(self,checkpoint=None):
        with np.load(checkpoint or RELEASE/'wrap.npz',allow_pickle=False) as data:
            self.mean,self.scale,self.W,self.gains=(data[k] for k in ('mean','scale','W','gains'))
        self.vertical=np.array([0.,0.,1.])

    def action(self,sim):
        d=sim.d
        x=observe(d.xpos[53+JOINTS],d.xpos[1],sim.tick/60,self.vertical)
        z=np.clip((x-self.mean)/self.scale,-2.,2.)
        y=np.column_stack((np.ones(2),z,np.tanh(z)))@self.W
        return y

    def apply(self,sim):
        d=sim.d
        u=d.ctrl[52:]
        y=self.action(sim)
        arm,twist,reach,tuck,flex,trunk=self.gains
        # Each update starts from the live SOMA policy. Only actuator
        # targets change. The runner, grip, solver and fall rules are identical.
        for side,(j,sign,knee) in enumerate(((19,1,39),(29,-1,47))):
            target=y[side,:4]+[twist,reach,0.,tuck]
            target=np.clip(target*sign,*sim.limits[j:j+4].T)
            u[j:j+4]+=arm*(target-u[j:j+4])
            u[knee]+=flex*(sign*np.clip(y[side,4],.2,2.25)-u[knee])
        lean=np.clip(y[:,5].mean()-.5,-.35,.45)
        u[[2,5,8]]+=trunk*lean
