"""Get up from the actual resting orientation. All support acts through forces."""
from functools import lru_cache
from rise_track import BRACE, KNEE
import numpy as np
import mujoco as mj
from scipy.spatial.transform import Rotation as R


def measured(values,phase):
    f=min(1.,max(0.,phase))*(len(values)-1)
    k=min(int(f),len(values)-2)
    return values[k]+(values[k+1]-values[k])*(f-k)


def ease(t):
    t=max(0.,min(1.,t))
    return t*t*(3.-2.*t)


@lru_cache(maxsize=2048)
def limb_target(frame,prone,sideways,lead_side,roll_sign,live):
    # The limb curve depends on the support side and tick. World yaw,
    # actual landing posture and physics forces are unique to each player.
    t=frame/60.
    load=ease((t-.42)/.50)
    stand=ease((t-.91)/(1.08 if live else .91))
    brace=ease(t/.30)*(1.-ease((t-.42)/.48))
    rock=ease((t-.60)/.32)*(1.-ease((t-.92)/.38))
    # Match the measured free-hand brace and staggered knee fold of
    # the grounded athlete, preserving the solver-selected support side.
    arm_load=measured(BRACE,t/1.36)*(1.-stand)
    tuck=(measured(KNEE,t/1.36)-88.)*.0032*arm_load
    q=np.zeros(52)
    q[[2,5,8]]=(.07 if prone else .18)*(1.-stand)+.025
    q[[0,3,6]]+=roll_sign*.065*brace
    q[[1,4,7]]-=roll_sign*.07*rock
    q[11]=-.16*(1-stand)
    for side,sign in enumerate((1,-1)):
        j=36+8*side
        if prone:
            hip,knee,foot=-1.45,1.94,.22
        elif sideways:
            hip,knee,foot=-1.25,1.68,.03
        else:
            hip,knee,foot=-1.04,1.16,-.14
        lead=side==lead_side
        # Angles are relative to the pelvis, including its forward pitch.
        lunge=np.array([-1.83,2.05,-.54]) if lead else np.array([-.37,1.94,.36])
        # Flex the lead leg first. The free knee trails the weight
        # transfer, so both knees never straighten at the same rate.
        step=ease((t-(.33 if lead else .52))/.47)
        drive=stand if lead else ease((stand-.10)/.90)
        planted=lunge*(1-drive)+np.array([-.26,.32,-.11])*drive
        q[[j,j+3,j+4]]=np.array([sign,sign,1])*((1-step)*np.array([hip,knee,foot])+step*planted)
        q[j+3]+=sign*tuck*(.42 if lead else .78)
        q[j+1]=sign*(.31-.23*stand)
        a=19+10*side
        push=np.array([-1.17,.15,-1.32,.64]) if prone else np.array([.84,.02,-1.22,.45])
        if not lead:
            push+=np.array([-.18,.23,.04,.25])*brace
            push+=np.array([-.22,.21,-.09,-.26])*arm_load
        elif not prone:
            push+=np.array([-.95,.14,.13,.60])*brace
        q[a:a+4]=sign*((1-load)*push+load*np.array([-.31+.5*stand,.13,-1.24,.73-.36*stand]))
    return q


class Rise:
    def __init__(self,s,i):
        self.i=i
        self.root=i*53+1
        self.sl=slice(52*i,52*(i+1))
        self.first=s.tick
        d=s.d
        self.start=d.qpos.reshape(-1,59)[i,7:].copy()
        self.z0=d.xpos[self.root,2]
        self.initial=d.xquat[self.root].copy()
        self.target=self.initial.copy()
        self.end=np.empty(4)
        mat=d.xmat[self.root].reshape(3,3)
        # A side landing already has a shoulder in reach of the turf.
        # Do not unwind this into a flat two-foot sit-up.
        self.sideways=abs(mat[2,1])>.55
        self.prone=mat[2,0]<0 and not self.sideways
        # A supine athlete sits toward his heels. A prone athlete brings
        # one knee underneath and faces toward the head of the fall.
        # A lateral fall preserves the forward axis. Do not yaw across
        # the grounded shoulder to face along the athlete's spine.
        axis=mat[:2,0] if self.sideways else mat[:2,2]*(1 if self.prone else -1)+.42*mat[:2,0]
        self.yaw=R.from_rotvec([0,0,np.arctan2(axis[1],axis[0])]).as_quat(scalar_first=True)
        # SOMA's first limb pair is the right side (-Y). With left
        # shoulder up, lead with the left leg and brace on the right.
        self.side=int(mat[2,1]>0)
        if abs(mat[2,1])<.12:
            self.side=int(d.xpos[self.root+39,2]<d.xpos[self.root+47,2])
        self.roll_sign=1. if self.side else -1.
        self.force=np.zeros(3)
        self.inverse=np.empty(4)
        self.error=np.empty(4)
        self.delta=np.empty(3)
        self.live=s.live_controls
        self.elapsed=0
        self.stand=0.
        self.clearance=np.zeros(2)
        self.cheer=False

    @property
    def frame(self):
        return R.from_quat(self.target,scalar_first=True)

    def prepare(self,s,goal):
        # Fold into supported sitting / hands and knees, plant one foot,
        # transfer weight forward over it, then extend both legs.
        t=self.elapsed/60.
        self.elapsed+=1
        gather=ease(t/.58)
        load=ease((t-.42)/.50)
        stand=ease((t-.91)/(1.08 if self.live else .91))
        self.power=ease(t/.32)
        self.stand=stand
        # Roll onto the loaded forearm, bring the trailing knee under the
        # hip, then rock the chest over the lead boot before extending.
        brace=ease(t/.30)*(1.-ease((t-.42)/.48))
        rock=ease((t-.60)/.32)*(1.-ease((t-.92)/.38))
        pitch=(.96 if self.prone else -.12 if self.sideways else -.32)*(1.-load)+.34*load
        roll=(.20 if self.prone else .58 if self.sideways else .50)*self.roll_sign*brace
        # Interpolate the shortest rotation in MuJoCo's native WXYZ order.
        self.delta[:]=roll,pitch*(1.-stand)+.045*stand+.15*rock,.18*roll
        self.end[:]=self.yaw
        mj.mju_quatIntegrate(self.end,self.delta,1.)
        mj.mju_subQuat(self.delta,self.end,self.initial)
        self.target[:]=self.initial
        mj.mju_quatIntegrate(self.target,self.delta,gather)
        base=.40 if self.prone else .28 if self.sideways else .19
        self.delta_brace=measured(BRACE,t/1.36)*(1.-stand)
        self.height=(1-gather)*self.z0+gather*((1-load)*base+load*(.52+.465*stand))
        self.height-=.042*self.delta_brace
        q = limb_target(self.elapsed-1,self.prone,self.sideways,self.side,self.roll_sign,self.live)
        # Live pair overrides below must never modify a cached goal.
        if not getattr(s,'independent',False):
            q=q.copy()
        if self.i==0 and not getattr(s,'independent',False):
            q[19:23]=[.38,.03,-.95,2.43]
        if self.live and self.i==1 and not s.injured & 2 and s.downed[0]<999 and t>2.0 and s.d.xpos[self.root,2]>.83:
            # Right fist pump, then settle. No celebration after a missed tackle.
            u=t-2.0
            effort=ease(u/.32)*(1-ease((u-.76)/.45))
            punch=ease(u/.33)*(1-ease((u-.38)/.26))
            q[19:23]+=effort*(np.array([-1.17,.38,-.5+.99*punch,1.86-.89*punch])-q[19:23])
            q[2]-=.10*effort
            q[6]+=.18*effort
            self.cheer=effort>.4
        goal[:]=np.clip(self.start*(1-gather)+q*gather,*s.limits.T)
        if getattr(s,'independent',False) and self.elapsed>21:
            # The solo ramp has reached full power. These motors remain
            # untouched until the next reset of this world.
            return
        # Restore active tone progressively. Support legs take body weight.
        power=np.full((52,1),1.)
        power[:9]=2.7
        power[36:]=2.65
        power+=(s.landing.strength[self.i]-power)*(1-self.power)
        sl=self.sl
        s.m.actuator_gainprm[sl]=s.gain[sl]*power
        s.m.actuator_biasprm[sl]=s.bias[sl]*power
        s.m.dof_damping[s.dofs[sl]]=s.damping[s.dofs[sl]]-s.bias[sl,2]*.38

    def guide(self,g):
        pose=g.qpos.reshape(-1,59)[self.i]
        pose[2]=self.height
        pose[3:7]=self.target

    def support(self,s):
        d=s.d
        root=self.root
        # Bounded balance assistance, analogous to the running stabilizer.
        # No live body is translated, rotated or anchored to the field.
        v=d.qvel.reshape(-1,58)[self.i]
        dz=self.height-d.xpos[root,2]
        self.force[:2]=np.clip(-v[:2]*6.,-6.,6.)
        self.force[2]=np.clip(7.8-3.6*self.stand+155*dz-18*v[2],-8,19)
        if self.live:
            # A critically damped push from the half-kneel, then unload
            # the lift. The free player steps off the other player's pads.
            self.force[2]=np.clip(7.4-3.2*self.stand+115*dz-23*v[2],-8,14)
            self.force[:2]+=self.clearance
        d.xfrc_applied[root,:3]=self.power*s.m.body_subtreemass[root]*self.force
        for j,gain,drag,cap in [(root,310,28,150),(root+9,155,17,85)]:
            # Both orientations are already unit quaternions in world space.
            # Avoid refitting a rotation matrix for every supported joint.
            mj.mju_negQuat(self.inverse,d.xquat[j])
            mj.mju_mulQuat(self.error,self.target,self.inverse)
            mj.mju_quat2Vel(self.delta,self.error,1.)
            d.xfrc_applied[j,3:]=self.power*np.clip(gain*self.delta-drag*d.cvel[j,:3],-cap,cap)
