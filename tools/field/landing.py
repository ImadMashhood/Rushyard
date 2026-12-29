"""Active ground response for the trained one-on-one experiment.

SOMA follows a new, body-relative goal on the ground. The reference skeleton
is scratch data. Get-up uses motors and bounded balance forces.
"""
from rise import Rise
import mujoco as mj
import numpy as np


def smooth(x):
    x = min(1., max(0., x))
    return x*x*(3.-2.*x)


def tone(impact):
    # Arcade tiers based on change in horizontal velocity, not injury estimates.
    return float(np.interp(impact, [0., 3., 4.5, 6., 7.5, 9.], [.88, .81, .70, .54, .38, .24]))


class Landing:
    def __init__(self, sim):
        self.ref = mj.MjData(sim.m)
        self.goal = np.zeros((2,52))
        self.correction = np.zeros_like(self.goal)
        self.start = np.zeros_like(self.goal)
        self.turn = np.zeros(2)
        self.active = np.zeros(2,bool)
        self.strength = np.ones(2)
        self.impact = np.zeros(2)
        self.approach = sim.d.qvel.reshape(-1,58)[:,:2].copy()
        self.hold = 1.
        self.tuck = 0.
        self.rising = {}
        self.clear = [0,0]
        self.blocked = [False,False]
        self.load = np.zeros(2)
        self.first_up = None

    def check_pile(self,s):
        # Integrate the vertical load between the two uniforms. A brush
        # against a glove is not a player lying on someone else's trunk.
        d=s.d
        self.load.fill(0.)
        force=np.empty(6)
        for k,c in enumerate(d.contact):
            a,b=s.body[c.geom]
            if min(a,b)<=0 or (a<=53)==(b<=53) or c.dist>0:
                continue
            mj.mj_contactForce(s.m,d,k,force)
            z=(c.frame.reshape(3,3).T@force[:3])[2]
            lower=int(a>53) if z>0 else int(b>53)
            part=(a if z>0 else b)-53*lower
            if part in (1,4,7,10,13,17,20,23,30,33,40,41,48,49):
                self.load[lower]+=abs(z)
        # A bounce can briefly unload a player who is still directly under
        # the other torso. Check projected hip/chest overlap as well.
        torso=d.xpos[[1,10,54,63]].reshape(2,2,3)
        delta=torso[1,:,None,:]-torso[0,None,:,:]
        cover=(delta[:,:,0]**2+delta[:,:,1]**2 < .32**2) & (abs(delta[:,:,2])<.56)
        vertical=torso[1,:,2].mean()-torso[0,:,2].mean()
        for i in range(2):
            above=vertical*(1-2*i)>.12 and cover.any()
            self.blocked[i]=above or (self.load[i]>45 and self.load[i]>self.load[1-i] and vertical*(1-2*i)>-.12)
            self.clear[i]=0 if self.blocked[i] else self.clear[i]+1
        if s.injured in (1,2):
            self.first_up=1 if s.injured==1 else 0
        elif max(s.downed)<999 and s.tick-max(s.downed)>=22:
            if self.first_up is None or self.blocked[self.first_up]:
                self.first_up=0 if self.blocked[1] else 1

    def roll_clear(self,s):
        # An injured player may be lying ON the healthy player.
        # Roll the upper body clear so neither rise has to clip through the other.
        if s.injured not in (1,2) or max(s.downed)==999 or s.tick-max(s.downed)<30:
            return
        lower=self.first_up
        if not self.blocked[lower] or s.grips:
            return
        lower_id,upper_id=1+lower*53,1+(1-lower)*53
        d=s.d
        delta=d.xpos[upper_id,:2]-d.xpos[lower_id,:2]
        radius=np.linalg.norm(delta)
        side=delta/radius if radius>.04 else np.array([0.,1.])
        speed=d.qvel[58*(1-lower):58*(1-lower)+2]@side
        push=450.*max(0.,min(1.,(1.45-speed)))
        d.xfrc_applied[upper_id,:2]=side*push
        d.xfrc_applied[upper_id,3:5]=np.array([-side[1],side[0]])*push*.15

    def can_rise(self,s,i,age):
        if not s.live_controls:
            delay=60+round(68*max(0.,.72-self.strength[i]))
            if i==1 and s.downed[0]<999:
                delay=max(delay,s.downed[0]-s.downed[1]+78)
            return age>=delay
        if s.out & (1<<i) or self.clear[i]<12:
            return False
        # The defender gets off first unless he is pinned underneath.
        first=self.first_up if self.first_up is not None else 1
        if first!=i and not s.out & (1<<first) and s.downed[first]<999 and self.strength[first]>.05:
            other=self.rising.get(first)
            ready_height=.78 if s.injured & (1<<i) else .50
            if other is None or other.elapsed<70 or s.d.xpos[53*first+1,2]<ready_height:
                return False
        # The healthy player leads after a knee strike, in either role.
        priority=first if s.injured in (1,2) else 1
        delay=34 if i==priority else 96
        if first==i and self.blocked[1-i]:
            delay=30
        normal=delay+round(30*max(0.,.72-self.strength[i]))
        return age>=normal*(2 if s.heavy & (1<<i) else 1)

    def prepare(self, s):
        d = s.d
        if s.live_controls and min(s.downed)<999:
            self.check_pile(s)
        if s.tick <= 12:
            # Short average to reject single-substep collision spikes.
            mj.mj_subtreeVel(s.m,d)
            delta = np.linalg.norm(d.subtree_linvel[s.orig,:2]-self.approach,axis=1)
            self.impact += .24*(delta-self.impact)
        for i in range(2):
            if s.downed[i] == 999 or (i == 0 and s.resumed):
                continue
            age = s.tick-s.downed[i]
            if not self.active[i]:
                self.active[i] = True
                self.strength[i] = tone(self.impact[i])
                self.start[i] = d.qpos.reshape(-1,59)[i,7:]
                self.goal[i] = self.start[i]
                # Yield toward the lower shoulder and follow the existing roll.
                dy = d.xpos[i*53+33,2]-d.xpos[i*53+23,2]
                self.turn[i] = np.tanh(7*dy + .18*d.qvel[58*i+5])
                if i == 0:
                    s.recovering = False
                    s.steady = 0
            if (i not in self.rising and self.can_rise(s,i,age) and self.strength[i]>.05
                    and not s.grips and abs(d.qvel[58*i+2])<1.25):
                self.rising[i]=Rise(s,i)
            if i in self.rising:
                rise=self.rising[i]
                rise.clearance.fill(0.)
                if s.live_controls and s.downed[1-i]<999:
                    delta=d.xpos[1+53*i,:2]-d.xpos[1+53*(1-i),:2]
                    gap=np.linalg.norm(delta)
                    if gap<.98:
                        if gap<.02:
                            delta=np.array([0.,1. if i else -1.])
                        rise.clearance[:]=delta/max(.02,np.linalg.norm(delta))*min(6.,(.98-gap)*12)
                lead=self.rising.get(self.first_up)
                wait=(lead is not None and self.first_up!=i and lead.elapsed<70)
                if not s.live_controls or (self.clear[i]>=12 and not wait) or rise.stand>.75:
                    rise.prepare(s,self.goal[i])
            else:
                self.brace(s,i,age)
        # Existing holds can survive the defender touching down first. Never
        # create new grabs on the ground. Let tension or separation break them.
        if self.active[1]:
            end = min(s.downed[1]+27, max(s.downed)+14)
            self.hold = (1.-smooth((s.tick-end+9)/9))*min(1.,self.strength[1]/.5)
            if self.strength[1] <= .05:
                self.hold = 0.

    def brace(self,s,i,age):
        sl = slice(i*52,(i+1)*52)
        q = self.start[i]
        a = self.goal[i]
        x = s.d.xpos[i*53:]
        load = self.strength[i]
        fade = smooth(age/9)
        gain = 1.-fade*(1.-load)
        s.m.actuator_gainprm[sl] = s.gain[sl]*gain
        s.m.actuator_biasprm[sl] = s.bias[sl]*gain
        dofs = s.dofs[sl]
        s.m.dof_damping[dofs] = s.damping[dofs]-s.bias[sl,2]*(1.-gain)*.84
        if load <= .05:
            return

        # Absorb in flexion, then bring knees under control and lift the
        # head slightly if lying face up. Preserve asymmetry at touchdown.
        roll = self.turn[i]
        recover = smooth((age-15)/24)
        face_down = smooth((x[1,2]-x[10,2]+.02)/.18)
        # An extended leg settles on turf when prone. A bent knee braces
        # instead when rolling onto a hip or the back.
        prone = max(face_down,smooth(-s.d.xmat[i*53+1,6]))
        extend = recover*prone
        desired = q*.22
        desired[[2,5,8]] += [.16,.09,.11]
        desired[[0,3,6]] += roll*(.05+.08*recover)
        desired[[11,15]] += np.array([.21,.08])*(1.-1.6*prone)
        desired[[2,5,8]] *= 1.-.9*extend
        for side,sign in enumerate((1,-1)):
            j = 36+8*side
            bend = .76+.24*sign*roll+.18*recover
            desired[j] -= sign*bend*.68
            desired[j+1] += sign*.16
            desired[j+3] += sign*bend
            desired[j:j+4] *= 1.-.92*extend
            # Move a hanging foot down along the hip's rotation axes. This
            # is a bounded joint target, never a constraint to the ground.
            ankle = x[44+8*side]
            span = ankle-x[40+8*side]
            axes = s.d.xaxis[53*i+j+1:53*i+j+4]
            dz = axes[:,0]*span[1]-axes[:,1]*span[0]
            desired[j:j+3] -= recover*min(.65,2.*max(0.,ankle[2]-.09))*dz
            arm = 16+10*side
            if i == 1 and side in s.grips:
                # Keep existing contact, don't pull an attached hand to chest.
                desired[arm:arm+10] = q[arm:arm+10]
            elif i == 0 and side == 0:
                # The ball follows the right palm in PlayerMotion.cpp.
                desired[19:23] = [.38,.03,-.95,2.43]
            else:
                # A loaded forearm stays wider to catch the fall. Fold a
                # free one toward the ribs as the roll finishes.
                height = min(x[24+side*10,2],x[27+side*10,2])
                supported = 1.-smooth((height-.08)/.20)
                reach = max(1.-recover,supported*prone)
                desired[arm+3:arm+7] = sign*np.array([.1-.48*reach,.20,
                                                      -.93+.46*reach,1.92-.74*reach])
        # Rate-limit each joint, particularly if the elbow started extended.
        a += np.clip(desired-a,-.105,.105)
        np.clip(a,*s.limits.T,out=a)

    def references(self,s,ids,target,rot,vel):
        # Keep root orientation and roll from live physics instead of asking
        # a grounded player to track an upright running reference.
        g = self.ref
        g.qpos[:] = s.d.qpos
        for i in np.flatnonzero(self.active):
            g.qpos.reshape(-1,59)[i,7:] = self.goal[i]
        for rise in self.rising.values():
            rise.guide(g)
        mj.mj_kinematics(s.m,g)
        for row,i in enumerate(ids):
            if not self.active[i]:
                continue
            bone = slice(i*53+1,i*53+54)
            target[row] = g.xpos[bone]
            rot[row] = g.xquat[bone][:,[1,2,3,0]]
            vel[row] = 0.

    def drive(self,s):
        if not (self.active[0] or s.recovering or s.resumed):
            # Protect the ball during a committed fall, before the first knee
            # reaches the ground. Leave a balanced runner free to escape.
            effort = smooth((s.lean-32)/26)*smooth(-s.d.qvel[2]/1.1)
            self.tuck += .28*(effort-self.tuck)
            u = s.d.ctrl[19:23]
            u += self.tuck*.86*np.clip([.38,.03,-.95,2.43]-u,-1.65,1.65)
        for i in np.flatnonzero(self.active):
            u = s.d.ctrl.reshape(-1,52)[i]
            age = s.tick-s.downed[i]
            if self.strength[i] <= .05:
                u[:] = self.start[i]
                continue
            if s.tick%2 == 0:
                # Constrain the pretrained tracker's corrective torque when
                # pinned. A blocked limb must not launch the whole body.
                error = np.clip(u-self.goal[i],-.42,.42)
                self.correction[i] += .4*(error-self.correction[i])
            blend = smooth(age/6)
            response = .42
            if i in self.rising:
                response -= .26*self.rising[i].power
            target = self.goal[i]+response*self.correction[i]
            u[:] = np.clip((1.-blend)*self.start[i]+blend*target,*s.limits.T)
