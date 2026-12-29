"""1v1 impact cues. All thresholds are for game feel, not injury diagnosis."""
import numpy as np
from math import atan2, pi, sqrt


class RotationRead:
    def __init__(self,d,k):
        self.k=k
        self.base=53*k
        self.forward=d.xmat[self.base+1,::3][:2].copy()
        self.forward/=max(.001,np.linalg.norm(self.forward))
        self.last=self.angle(d)
        self.pitch=self.speed=self.planted=0
        self.forecast=self.inverted=self.saved=False
        self.last_feet=self.heel(d)

    def angle(self,d):
        spine=d.xpos[self.base+13]-d.xpos[self.base+1]
        return atan2(spine[:2]@self.forward,spine[2])

    def heel(self,d):
        return max(d.xpos[self.base+44,2],d.xpos[self.base+52,2])

    def update(self,d,standing,foot_loaded,knee_escape):
        b=self.base
        a=self.angle(d)
        change=(a-self.last+pi)%(2*pi)-pi
        self.pitch+=change
        self.speed+=.32*(60*change-self.speed)
        self.last=a
        heel=self.heel(d)
        rush=(heel-self.last_feet)*60
        self.last_feet=heel
        hip=d.xpos[b+1,2]
        vz=d.qvel[58*self.k+2]
        # Ballistic time left until hip drops through a crouched stance.
        time=min(.65,max(0.,(vz+sqrt(vz*vz+19.62*max(0.,hip-.72)))/9.81))
        future=self.pitch+self.speed*time
        cue=0
        if not self.forecast and standing and self.pitch>.76 and self.speed>4 and future>4.8:
            self.forecast=True
            cue=8
        if not self.inverted and heel>d.xpos[b+17,2] and heel>hip+.19 and rush>3.7:
            self.inverted=True
            cue=10
        # Three real support samples after a full rotation or knee escape.
        upright=standing and abs(a)<.62 and hip>.64 and abs(vz)<2.8
        self.planted=self.planted+1 if foot_loaded and upright else 0
        if self.planted>=3 and not self.saved and (self.pitch>5.55 or knee_escape):
            self.saved=True
            return 9
        return cue

    def assist(self,d):
        # Only help when rotation has already brought the feet underneath.
        # Keep linear and angular momentum free. Never reposition the root.
        if self.pitch<4.65 or self.pitch>6.9 or self.saved or self.speed<.2:
            return
        k=self.k
        v=d.qvel[k*58+2]
        u=d.ctrl.reshape(2,52)[k]
        flex=min(1.,max(.12,-v*.22))
        lead=1. if d.xpos[self.base+44,2]<d.xpos[self.base+52,2] else -1.
        for start,side in ((36,1),(44,-1)):
            # Hip, knee and ankle absorb the landing asymmetrically.
            depth=flex*(1+.16*lead*side)
            for idx,goal in ((start,.48*depth),(start+3,side*.89*depth),(start+4,-.32*depth)):
                u[idx]+=.52*(goal-u[idx])
        # Extend the free arm for support while retaining the ball.
        if d.xpos[self.base+1,2]<1.1:
            u[29:33]+=.43*(np.array([.32,-.51,.17,-.35])-u[29:33])
