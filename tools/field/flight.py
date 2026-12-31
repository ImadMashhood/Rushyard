"""SOMA launch, free descent and turf impact. Pair contact is resolved in Single."""
import mujoco as mj
import numpy as np
from landing import Landing
from rise import Rise
from contact import Pair, coordinates, WIDTH, world


class Flight(Pair):
    def __init__(self,net,independent=False):
        # Detached bodies only collide with the turf. Do not simulate a
        # second, invisible athlete in each independent recovery world.
        super().__init__(net,world(1) if independent else None)
        # The pair sweep in Single owns athlete-to-athlete hits. This
        # separate predictor lets each body hit the ground independently.
        body = self.m.geom_bodyid != 0
        self.m.geom_contype[body]=0
        self.m.geom_conaffinity[body]=1
        self.m.geom_contype[~body]=1
        self.last=np.zeros(len(self.orig),int)
        self.live_controls=True
        self.landing=Landing(self)
        self.raw_control=None
        self.independent=independent
        self.half_steps=False
        self.light_ticks=0
        self.allow_light=False
        self.cpu_background=False
        self.rise_hit=False
        self.defer_step=False
        self.passive_fall=False
        self.helmet=self.m.body("p0_Head").id
        self.pads=self.m.body("p0_Chest").id

    def follow(self, poses, cmd):
        job = self.advance_flight(poses, cmd)
        try:
            request = next(job)
            if request is not None:
                sim, ground = request
                sim.predict(ground)
            next(job)
        except StopIteration as end:
            return end.value
        raise RuntimeError("flight requested two inferences in one tick")

    def advance_flight(self,poses,cmd,track=None,prior=None):
        phase=cmd[10:10+len(self.orig)].astype(int)
        active=phase>0
        new=active & (phase!=self.last+1) | (phase==1)
        if not active.any():
            self.last=phase
            return poses
        velocity=cmd[4:8].reshape(2,2)[:len(active)]
        if not (active & ~new).any():
            self.reset(poses,velocity,cmd[8],False,np.zeros(2),
                       frames=None if prior is None else (prior,track))
        solo=bool(int(cmd[12]) & 32768) and bool(active[0])
        if new[0] or not solo:
            self.landing.rising.clear()
            self.landing.active[:]=False
        self.d.xfrc_applied.fill(0.)
        if track is None:
            track=coordinates(poses[1],self.limits)
        q=self.d.qpos.reshape(-1,59)
        v=self.d.qvel.reshape(-1,58)
        if not self.independent or new[0]:
            q[new]=track[new]
        # The last plant drives takeoff. After release, never zero out
        # angular momentum or overwrite the pelvis on the way down.
        launch=(phase<=9) | new
        if self.independent and self.detached:
            # reset() inherited the last two solved poses, including spin.
            launch[0]=False
        if not self.independent or launch[0]:
            q[launch,:7]=track[launch,:7]
            v[launch,:2]=velocity[launch]
            v[launch,2]=np.clip((poses[1,launch,2]-poses[0,launch,2])/cmd[8],-2.1,1.8)
            v[launch,3:6]=0
        if self.passive_fall:
            if new[0]:
                # Already falling at handoff. Preserve the measured descent
                # beyond the usual dive launch cap and leave pitch unforced.
                v[0,2]=np.clip((poses[1,0,2]-poses[0,0,2])/max(cmd[8],.008),-6.,0.)
                self.m.actuator_gainprm[:52]=0.
                self.m.actuator_biasprm[:52,:2]=0.
                self.m.actuator_biasprm[:52,2]=self.bias[:52,2]*.15
                # Resist helmet snap-back on the turf without driving a pose.
                self.m.dof_damping[self.dofs[9:16]]+=6.
        else:
            v[phase==9,4]=1.35
        v[~active]=0
        # Between launch and landing the previous post-step forward pass
        # already describes this state. Only a new plant changes the root.
        if not self.independent or launch[0] or new[0]:
            mj.mj_forward(self.m,self.d)
        self.disabled[:]=~active
        self.tick=int(phase.max())
        # A clean carrier dive keeps the same integrated body through the
        # whistle. Build the rise from its actual support side and heading.
        ready = (self.ground_ticks >= 5 and self.phase >= self.minimum
                 if self.independent else phase[0]>=42 and (q[0,2]<.60 or phase[0]>=60))
        if solo and ready and not self.landing.active[0]:
            self.landing.rising[0]=Rise(self,0)
            self.landing.active[0]=True
        rise=self.landing.rising.get(0)
        if self.passive_fall and rise is None:
            # The carrier drives one boot down through the release. Share
            # the pulse with the pads so the trunk follows the helmet.
            # Never pin the body to a pose or drive it through the turf.
            if self.tick==1:
                # Project backwards along the struck player's local forward
                # axis, independent of which end zone the return targets.
                back=-self.d.xmat[self.pads].reshape(3,3)[:2,0]
                self.kick_axis=back/max(.1,np.linalg.norm(back))
            if self.tick<=4:
                impact=(1.,.92,.66,.33)[self.tick-1]
                self.d.xfrc_applied[self.helmet,:2]=self.kick_axis*(650.*impact)
                self.d.xfrc_applied[self.pads,:2]=self.kick_axis*(1210.*impact)
            if self.tick<=16:
                pulse=(.12,.25,.35,.55,.74,.91,1.,.92,.76,.62,.49,.36,.21,.13,.07,.04)[self.tick-1]
                clearance=np.clip((self.d.xpos[self.helmet,2]-.15)/.22,0.,1.)
                load=pulse*clearance
                self.d.xfrc_applied[self.helmet,2]=-820.*load
                self.d.xfrc_applied[self.pads,2]=-1180.*load
            if self.independent:
                yield None
            if self.defer_step:
                yield 8, None
            else:
                mj.mj_step(self.m,self.d,nstep=8)
                mj.mj_forward(self.m,self.d)
            # Rise.prepare restores the motors for the eventual get-up.
            self.last=phase
            return
        if rise is not None:
            rise.prepare(self,self.landing.goal[0])
        # Keep inference at 30 Hz and integrate the joints at 480 Hz.
        # Keep the same MuJoCo world, joints, ground reactions and rise
        # clock. A safe late rise fades the neural residual over six steps.
        # A threat forces fresh inference immediately, even on an odd tick.
        light = (self.independent and self.allow_light and not self.rise_hit
                 and (self.cpu_background or (rise is not None and rise.elapsed > 12))
                 and self.raw_control is not None and not new.any())
        wake = self.rise_hit or (self.light_ticks > 0 and not light)
        self.light_ticks = min(6,self.light_ticks+1) if light else 0
        if not light and (wake or new.any() or self.raw_control is None or self.tick%2==0):
            yield self, self.landing if rise is not None else None
            self.raw_control=self.d.ctrl.copy()
        elif self.independent:
            yield None
        if not self.independent or rise is None:
            # Independent misses keep their authored fall target and the
            # physical floor. Do not touch the main solver's arithmetic.
            if light:
                w=.52*(1.-self.light_ticks/6.)
                self.d.ctrl[:]=w*self.raw_control+(1.-w)*track[:,7:].ravel()
            else:
                self.d.ctrl[:]=.52*self.raw_control+.48*track[:,7:].ravel()
        if rise is not None:
            if light:
                w=.27*(1.-self.light_ticks/6.)
                self.d.ctrl[:52]=w*self.raw_control[:52]+(1.-w)*self.landing.goal[0]
            else:
                self.d.ctrl[:52]=.27*self.raw_control[:52]+.73*self.landing.goal[0]
        elif solo and phase[0]>9:
            # Damp the pitch impulse and tuck the knees as the pads land.
            v[0,3:6]=np.clip(v[0,3:6]*.88,-3.,3.)
            if phase[0]>=20:
                if light:
                    w=.2*(1.-self.light_ticks/6.)
                    self.d.ctrl[36:52]=(1.-w)*track[0,43:59]+w*self.raw_control[36:52]
                else:
                    self.d.ctrl[36:52]=.8*track[0,43:59]+.2*self.raw_control[36:52]
        substeps=8
        if self.independent:
            substeps=4 if self.half_steps else 8
            self.m.opt.timestep=1./(substeps*60)
        if self.defer_step:
            yield substeps, rise
        else:
            if rise is None:
                mj.mj_step(self.m,self.d,nstep=substeps)
            else:
                for _ in range(2):
                    rise.support(self)
                    mj.mj_step(self.m,self.d,nstep=substeps//2)
            mj.mj_forward(self.m,self.d)
        if self.independent:
            self.last=phase
            return
        solved=self.snapshot()[6:].reshape(2,WIDTH)
        result=poses.copy()
        for k in np.flatnonzero(active):
            if not new[k]:
                result[0,k]=self.previous[k]
            a=result[1,k,3:].reshape(-1,4)
            b=solved[k,3:].reshape(-1,4)
            b[(a*b).sum(1)<0]*=-1
            fade=(188-phase[k])/25 if solo and k==0 else (60-phase[k])/20
            w=(.98 if solo and k==0 else .87)*min(1.,phase[k]/7,fade)
            # Reconcile the control capsule and the solved pose gradually.
            offset=solved[k,:3]-result[1,k,:3]
            offset[:2]*=min(1.,.70/max(.001,np.linalg.norm(offset[:2])))
            amount=min(1.,max(0.,(phase[k]-8)/7),fade)
            result[1,k,:3]+=offset*(amount*amount*(3-2*amount))
            a+=w*(b-a)
            a/=np.linalg.norm(a,axis=1,keepdims=True)
        self.previous=result[1].copy()
        self.last=phase
        return result
