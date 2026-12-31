"""Live SOMA tackle pair. The UE host owns possession and the whistle.
Each packet advances the shared MuJoCo world to an absolute 60 Hz tick.
Only the two entry poses are kinematic. Thereafter only forces change motion.
"""
import argparse
from concurrent.futures import Future, ThreadPoolExecutor
from threading import get_ident
from contextlib import contextmanager
from functools import lru_cache
import os
import socket
import time
from pathlib import Path

import mujoco as mj
import numpy as np
from scipy.spatial.transform import Rotation as Rot
from field import FUTURE, engine, world

# Order matches PhysicalPair.h. UE sends world rotations relative to the
# standing bind, reflected to the tracker's right-handed (+Y left) space.
INDEX = np.array([0,3,9,12,16,29,19,32,22,33,23,36,26,47,39,48,40,51,43,52,44])
WIDTH = 3 + 4*len(INDEX)
POSE = 2*WIDTH
HEADER = 13
# The SOMA reference is a T-pose. Rushyard's palms hang beside the thighs.
BIND = np.zeros(len(INDEX))
BIND[7:13] = [-1.34,1.34,-1.50,1.50,-1.50,1.50]
OFFSET = Rot.from_euler('x',np.tile(BIND,2)[:,None])
TRIO_OFFSET = Rot.from_euler('x',np.tile(BIND,3)[:,None])
# The left hip and knee mirror the right. LeftFoot_x and LeftHand_x
# both use positive Y in one.xml, the same sign as the right side.
# First joint index, world child, world parent, intrinsic Euler axes, signs.
CHAINS = [(0,1,0,'ZXY',(1,-1,1)), (9,3,2,'ZXY',(1,-1,1)),
          (13,4,3,'ZXY',(1,-1,1)), (16,6,2,'YXZ',(1,-1,1)),
          (19,8,6,'YZX',(1,1,-1)), (23,12,10,'XYZ',(-1,1,1)),
          (26,5,2,'YXZ',(-1,-1,1)), (29,7,5,'YZX',(-1,1,-1)),
          (33,11,9,'XYZ',(-1,1,1)), (36,14,0,'YXZ',(1,-1,1)),
          (40,18,16,'YXZ',(1,-1,1)), (44,13,0,'YXZ',(-1,-1,1)),
          (48,17,15,'YXZ',(1,-1,1))]


HINGES = ((22,10,8,2,1),(32,9,7,2,1),(39,16,14,1,1),
          (43,20,18,1,1),(47,15,13,1,-1),(51,19,17,1,-1))
# Convert all relative frames together. Per-link from_matrix calls each check
# orthogonality separately, which costs more than the rotations themselves.
_PAIRS = [(c,p) for _,c,p,_,_ in CHAINS]+[(2,1)]+[(c,p) for _,c,p,_,_ in HINGES]
_CHILD, _PARENT = np.array(_PAIRS).T
_EULER = []
for _order in sorted({chain[3] for chain in CHAINS}):
    _ids = np.array([i for i,c in enumerate(CHAINS) if c[3]==_order])
    _cols = np.array([CHAINS[i][0] for i in _ids])[:,None]+np.arange(3)
    _EULER.append((_order,_ids,_cols,np.array([CHAINS[i][4] for i in _ids])))
_HCOL, _AXES, _SIGN = np.array([(j,axis,sign) for j,_,_,axis,sign in HINGES]).T


@lru_cache(maxsize=14)
def bind_offset(count):
    if count == 2:
        return OFFSET
    if count == 3:
        return TRIO_OFFSET
    return Rot.from_euler('x', np.tile(BIND, count)[:,None])


def coordinates(pose, limits):
    count=len(pose)
    q = np.zeros((count,59))
    bind = bind_offset(count)
    q[:,:3] = pose[:,:3]
    rot = (Rot.from_quat(pose[:,3:].reshape(-1,4))*bind).as_matrix().reshape(count,-1,3,3)
    local=rot[:,_PARENT].transpose(0,1,3,2) @ rot[:,_CHILD]
    frames=Rot.from_matrix(np.concatenate((rot[:,0],local.transpose(1,0,2,3).reshape(-1,3,3))))
    q[:,3:7] = frames[:count].as_quat()[:,[3,0,1,2]]
    a = q[:,7:]
    for order,ids,cols,sign in _EULER:
        idx=(ids[:,None]+1)*count+np.arange(count)
        angles=frames[idx.ravel()].as_euler(order).reshape(-1,count,3)
        a[:,cols]=angles.transpose(1,0,2)*sign
    start=(1+len(CHAINS))*count
    spine=frames[start:start+count]**.5
    a[:,3:6] = a[:,6:9] = spine.as_euler('ZXY')*[1,-1,1]
    hinges=frames[start+count:].as_rotvec().reshape(-1,count,3)
    a[:,_HCOL]=hinges[np.arange(len(HINGES)),:,_AXES].T*_SIGN
    np.clip(a,limits[:,0],limits[:,1],out=a)
    return q


def knee_pads(root):
    # The base shin capsule starts 5 cm below the knee. Give the pad its
    # own turf-only shape so a loaded knee is detected before shin contact.
    from xml.etree.ElementTree import SubElement
    root.find('./geom[@name="floor"]').set('contype','9')
    for side in ('Left','Right'):
        shin=root.find(f'.//body[@name="p0_{side}Shin"]')
        SubElement(shin,'geom',name='pad_'+side,type='sphere',size='.075',pos='0 0 0',
                   contype='0',conaffinity='8',mass='0',solref='.012 1')


def predict_group(requests):
    """One inference for all enabled bodies due on this 30 Hz tick."""
    pending = []
    for sim, ground in requests:
        inputs = sim.observations(ground)
        if inputs is not None:
            pending.append((sim, *inputs))
    if not pending:
        return
    leader, _, first = pending[0]
    if len(pending) == 1:
        obs = {k:np.ascontiguousarray(x, dtype=np.float32) for k,x in first.items()}
    else:
        obs = {k:np.concatenate([row[k] for _,_,row in pending], dtype=np.float32)
               for k in first}
    action = leader.net.run(['joint_pos_targets'], obs)[0]
    if not np.isfinite(action).all() or action.shape != (sum(len(ids) for _,ids,_ in pending), 52):
        raise ValueError('Invalid motor targets')
    offset = 0
    for sim, ids, _ in pending:
        sim.apply_targets(ids, action[offset:offset+len(ids)])
        offset += len(ids)


class Pair:
    def __init__(self,net,model=None):
        self.net = net
        self.m = m = world(2) if model is None else model
        self.d = mj.MjData(m)
        self.guide = mj.MjData(m)
        m.opt.timestep = 1/480
        self.gain = m.actuator_gainprm.copy()
        self.bias = m.actuator_biasprm.copy()
        self.orig = np.arange(1, m.nbody, 53)
        self.ids = self.orig[:,None]+INDEX
        self.limits = m.jnt_range[1:53]
        self.owner = (m.geom_bodyid-1)//53
        self.disabled = np.zeros(len(self.orig),bool)
        self.damping = m.dof_damping.copy()
        self.dofs = m.jnt_dofadr[m.actuator_trnid[:,0]]
        self.relax = np.zeros_like(self.d.ctrl)
        self.rest = np.zeros_like(self.d.ctrl)

    def reset(self,poses,velocity,dt,low,axis,frames=None):
        m,d = self.m,self.d
        self.tick = self.contacts = 0
        self.recovering = False
        self.steady = 0
        self.plant = -100
        self.release = None
        self.balance = np.zeros(5)
        self.calls = np.zeros(2,int)
        self.disabled[:] = False
        self.ko = False
        m.dof_damping[:] = self.damping
        m.actuator_gainprm[:] = self.gain
        m.actuator_biasprm[:] = self.bias
        mj.mj_resetData(m,d)
        prior,now = frames if frames is not None else (coordinates(p,self.limits) for p in poses)
        d.qpos[:] = now.ravel()
        mj.mj_differentiatePos(m,d.qvel,max(dt,.008),prior.ravel(),now.ravel())
        v = d.qvel.reshape(-1,58)
        v[:,:2] = velocity
        v[:,2] = np.clip(v[:,2],-2.5,2.5)
        np.clip(v[:,3:6],-5,5,out=v[:,3:6])
        np.clip(v[:,6:],-13,13,out=v[:,6:])
        # The simulation has narrower pads than the game mesh. Preserve
        # tangential speed and share only the closing component at pad touch.
        self.low = low
        approach = 0.
        if len(v)>1:
            approach = np.clip((v[0,:2]-v[1,:2])@axis,0,22)
            v[:2,:2] += np.array([[-1],[1]])*axis*approach*.31
        mj.mj_forward(m,d)
        # Correct foot clearance once at handoff, before either motor starts.
        for actor in range(len(v)):
            floor = min((c.dist for c in d.contact if 0 in c.geom and
                         actor in self.owner[c.geom]),default=0.)
            d.qpos[59*actor+2] -= floor
        mj.mj_forward(m,d)
        p,r,_,_ = self.state()
        self.entry = p.copy()
        self.reference = r.copy()
        self.drive = np.clip(v[:,:2].mean(0),-4,4)
        self.axis = axis.copy()
        self.closing = approach

    def state(self):
        d = self.d
        p = d.xpos[1:].reshape(-1,53,3)
        r = d.xquat[1:].reshape(-1,53,4)[:,:,[1,2,3,0]]
        vel = d.cvel[1:].reshape(-1,53,6)
        v = vel[:,:,3:]+np.cross(vel[:,:,:3],p-d.subtree_com[self.orig,None,:])
        return p,r,v,vel[:,:,:3]

    def predict(self,ground=None):
        predict_group([(self,ground)])

    def observations(self,ground):
        ids = np.flatnonzero(~self.disabled)
        if not len(ids):
            return
        p,r,v,w = self.state()
        # Track a braced version of the incoming stance as momentum decays.
        # The seven targets describe intent. The simulated pose is the input
        # on the next inference, including the other player's contact forces.
        t = FUTURE[None,:,None,None]/30.
        target = self.entry[ids,None] - self.entry[ids,None,0:1] + p[ids,None,0:1]
        target = np.repeat(target,7,axis=1)
        speed = self.drive*np.exp(-self.tick/22)
        target[...,:2] += speed*t
        target[...,2] += np.clip(self.entry[ids,0,2]-p[ids,0,2],-.08,.14)[:,None,None]
        u = np.zeros_like(target)
        u[...,:2] = speed
        future_rot = np.repeat(self.reference[ids,None],7,axis=1)
        if self.recovering and ids[0]==0:
            # Follow the live stride instead of holding the stance at impact.
            g = self.guide
            target[0] = g.xpos[1:54]
            target[0,:,:,:2] += t[0]*self.intent
            u[0,:,:,:2] = self.intent
            future_rot[0] = g.xquat[1:54][:,[1,2,3,0]]
        if ground is not None:
            ground.references(self,ids,target,future_rot,u)
        obs = dict(current_ground_heights=np.zeros(len(ids)),current_rigid_body_pos=p[ids],
                   current_rigid_body_rot=r[ids],current_rigid_body_vel=v[ids],
                   current_rigid_body_ang_vel=w[ids],mimic_future_pos=target,
                   mimic_future_rot=future_rot,
                   mimic_future_vel=u,mimic_future_ang_vel=np.zeros_like(target))
        return ids, obs

    def apply_targets(self, ids, action):
        self.d.ctrl.reshape(-1,52)[ids] = action.reshape(-1,52)
        self.calls[ids] += 1
        if 0 in ids:
            self.action = self.d.ctrl[:52].copy()

    def cut(self,stop):
        # End pursuit at the whistle. Ease into a weak hold of the actual
        # impact posture, retaining viscous joint resistance even for a KO.
        for i in np.flatnonzero(self.tick>=stop):
            sl = slice(52*i,52*(i+1))
            if not self.disabled[i]:
                self.rest[sl] = self.d.actuator_length[sl]
                self.relax[sl] = self.d.ctrl[sl]-self.rest[sl]
                self.disabled[i] = True
            t = (self.tick-stop[i])/60.
            limp = i==0 and self.ko
            residual = np.exp(-t*16)
            load = 0. if limp else .055+.945*residual
            self.m.actuator_gainprm[sl] = self.gain[sl]*load
            self.m.actuator_biasprm[sl] = self.bias[sl]*load
            dofs = self.dofs[sl]
            self.m.dof_damping[dofs] = self.damping[dofs] - self.bias[sl,2]*(1-load)*.67
            self.d.ctrl[sl] = 0. if limp else self.rest[sl]+residual*self.relax[sl]

    def guide_stride(self, pose, velocity):
        if not self.recovering:
            # Put extra spring into trunk and hips while they recover support.
            self.release = self.tick
            stabilizer = np.ones((52,1))
            stabilizer[:9] = 3.0
            stabilizer[36:] = 2.1
            self.m.actuator_gainprm[:52] = self.gain[:52]*stabilizer
            self.m.actuator_biasprm[:52] = self.bias[:52]*stabilizer
        self.recovering = True
        g = self.guide
        self.intent = velocity.copy()
        # Convert only the reference into model space. Never overwrite live
        # joint state, momentum or motor history at the end of a wrap.
        g.qpos[:] = coordinates(pose,self.limits).ravel()
        g.qpos[:2] += self.intent/60.
        g.qpos[2] = np.clip(g.qpos[2]-.04,.86,.94)
        mj.mj_kinematics(self.m,g)

    def support(self):
        # Capped translation and righting assists keep the two-way runner
        # connected to the authoritative path while the tracker drives joints.
        d,g = self.d,self.guide
        error = g.xpos[1]-d.xpos[1]
        velocity = np.r_[self.intent,0.]
        live = getattr(self,'live_controls',False)
        force = error*[115,115,205]+(velocity-d.qvel[:3])*[14,14,23]
        if live:
            # Bias toward the loaded stride. Avoid accelerating an airborne
            # torso just because the steering target is several steps ahead.
            if self.tick-self.plant>5:
                force[:2]*=.32
            force[:2]=np.clip(force[:2],-16.,16.)
            force[2]-=4*d.qvel[2]
        # Reduce lift if no cleat has loaded the ground this stride.
        airborne = self.tick - max(self.release,self.plant)
        force[2] += 3.8 - np.clip((airborne-12)*.65,0,14)
        # Apply horizontal assistance at the center of mass. Driving only
        # at the hips pitches the chest backward during reacceleration.
        d.xfrc_applied[1:54,:2] = self.m.body_mass[1:54,None]*np.clip(force[:2],-33,33)
        d.xfrc_applied[1,2] = self.m.body_subtreemass[1]*np.clip(force[2],-33,33)
        # A damped torso couple counteracts residual angular momentum.
        rel = g.xmat[1].reshape(3,3) @ d.xmat[1].reshape(3,3).T
        delta = Rot.from_matrix(rel).as_rotvec()
        d.xfrc_applied[1,3:] = np.clip((255 if live else 210)*delta-(26 if live else 16)*d.cvel[1,:3],-150,150)
        spine = d.xpos[10]-d.xpos[1]
        torso = g.xpos[10]-g.xpos[1]
        d.xfrc_applied[10,3:] = np.clip(6500*np.cross(spine,torso)-10*d.cvel[10,:3],-110,110)
        # Couple tracked intent to the moving stride with the model's own
        # damped position actuators. Preserve compliance in arms and ankles.
        residual = self.action - g.qpos[7:59]
        d.ctrl[:52] = g.qpos[7:59]+np.clip(residual,-.62,.62)*.58
        d.ctrl[36:52] = g.qpos[43:59]+np.clip(residual[36:],-.38,.38)*(.27 if live else .50)
        d.ctrl[:9] = g.qpos[7:16]+np.clip(residual[:9],-.16,.16)*(.24 if live else .44)

    def measure(self):
        d = self.d
        # A support sample must come from a runner heel or toe touching turf.
        for c in d.contact:
            if 0 in c.geom and self.m.geom_bodyid[max(c.geom)] in (44,45,52,53) and c.dist<=.003:
                self.plant = self.tick
                break
        h = d.xpos[1,2]
        torso = d.xpos[10]-d.xpos[1]
        lean = np.degrees(np.arctan2(np.linalg.norm(torso[:2]),torso[2]))
        slip = np.linalg.norm(d.qvel[:2]-self.intent)
        tilt = np.linalg.norm(d.cvel[10,:2])
        # Allow the airborne part of a stride after a real plant.
        stable = (h>.72 and lean<26 and slip<1.85 and tilt<5.2 and
                  abs(d.qvel[2])<2.0 and self.tick-self.plant<=14)
        self.steady = self.steady+1 if stable else 0
        self.balance[:] = (self.steady,h,lean,slip,self.tick-self.plant)

    def forces(self):
        d = self.d
        d.xfrc_applied[:] = 0
        if self.recovering or self.disabled.all():
            return
        # Equal and opposite pad impulse at shoulder height, then a yielding
        # hold while the tackler still has power. No springs after release.
        a,b = (1 if self.low else 10),63
        gap = d.xpos[b]-d.xpos[a]
        dist = np.linalg.norm(gap)
        direction = gap/max(dist,.001)
        grip = np.clip((dist-.43)*2800,-380,1350) if not self.disabled[1] else 0
        force = direction*grip
        if self.tick<4:
            force[:2] -= self.axis*self.closing*165*(1-self.tick/4)
        d.xfrc_applied[a,:3] = force
        d.xfrc_applied[b,:3] = -force

    def advance(self,tick,stop):
        if not self.tick and tick==0:
            self.cut(stop)
            self.predict()
        while self.tick<tick:
            self.cut(stop)
            if self.tick%2==0 and (self.tick or not self.calls.any()):
                self.predict()
            self.forces()
            if self.recovering:
                for _ in range(4):
                    self.support()
                    mj.mj_step(self.m,self.d,nstep=2)
            else:
                mj.mj_step(self.m,self.d,nstep=8)
            mj.mj_forward(self.m,self.d)
            owner = self.owner[self.d.contact.geom]
            self.contacts += int(np.sum((owner.min(axis=1)==0)&(owner.max(axis=1)==1)))
            self.tick += 1
            if self.recovering:
                self.measure()
        self.cut(stop)
        if self.disabled.all():
            self.d.xfrc_applied[:] = 0
        return self.snapshot()

    def snapshot(self):
        xyz = self.d.xpos[self.orig]
        rot = self.d.xquat[self.ids].reshape(-1,4)[:,[1,2,3,0]]
        out = (Rot.from_quat(rot)*OFFSET.inv()).as_quat().reshape(2,-1)
        return np.r_[self.tick,self.disabled,self.calls,self.contacts,np.c_[xyz,out].ravel()].astype('<f4')

    def secure(self,cmd):
        """One active receiver. Keep the unused pair slot outside contact."""
        tick=int(cmd[1])
        poses=np.repeat(cmd[5:].reshape(2,1,WIDTH),2,axis=1)
        poses[:,1,0]+=12.
        if tick==0:
            entry=cmd[3:5].copy()
            # Match the game-side speed retention curve. The first packet
            # still carries pre-contact velocity. Leave aerial momentum to
            # physics rather than pulling the hip down during the gather.
            self.secure_speed=float(np.linalg.norm(entry))
            factor=np.clip((self.secure_speed-1.5)/6.1,0.,1.)
            keep=.45+.33*factor*factor*(3.-2.*factor)
            self.secure_entry=entry*keep
            self.secure_wait=round(np.clip(poses[1,0,2]-1.06,0.,.48)*30.)
            self.reset(poses,np.array([self.secure_entry,[0.,0.]]),cmd[2],False,np.zeros(2))
            self.disabled[1]=True
            self.recovering=True
            self.release=0
            self.floor_touch=False
            self.m.actuator_gainprm[36:52]=self.gain[36:52]*1.5
            self.m.actuator_biasprm[36:52]=self.bias[36:52]*1.5
        g,d,m=self.guide,self.d,self.m
        g.qpos[:]=coordinates(poses[1],self.limits).ravel()
        mj.mj_kinematics(m,g)
        # Preserve movement through the first contact. Decelerate with
        # the same exponential response as the ball carrier in OneHit.
        self.intent=self.secure_entry*np.exp(-tick/12.) if not self.floor_touch else np.zeros(2)
        landing_age=max(0,tick-self.secure_wait)
        if tick%2==0:
            self.predict()
        if tick:
            for _ in range(4):
                self.support()
                # Preserve a relaxed two-handed cradle as the torso settles.
                d.ctrl[16:36]=g.qpos[23:43]+.22*np.clip(self.action[16:36]-g.qpos[23:43],-.5,.5)
                # MuJoCo retains xfrc_applied between steps. Explicitly
                # clear both knees before *every* substep including the
                # first grounded one. Never accumulate unbounded torque.
                d.xfrc_applied[41,2]=d.xfrc_applied[49,2]=0.
                if not self.floor_touch and landing_age>0:
                    d.xfrc_applied[1,2]-=m.body_subtreemass[1]*min(5.,landing_age*.25)
                    # Only assist a stalled squat under the low hip.
                    # A lateral roll or forward slide already moving down
                    # needs no knee impulse.
                    if landing_age>=20 and d.qvel[2]>-.52 and g.xpos[1,2]<.67:
                        knee=41 if g.xpos[41,2]<g.xpos[49,2] else 49
                        load=min(310.,(landing_age-19)*21.)
                        d.xfrc_applied[knee,2]=-load
                        d.xfrc_applied[1,2]-=.30*load
                mj.mj_step(m,d,nstep=2)
                if tick>6:
                    for c in d.contact:
                        if 0 in c.geom and c.dist<=.001:
                            body=max(m.geom_bodyid[c.geom])
                            if body in (1,4,7,10,40,41,48,49):
                                self.floor_touch=True
            mj.mj_forward(m,d)
        if tick in (30,40,59):
            print("SECURE",tick,"knees",d.xpos[[41,49],2],"down",self.floor_touch,flush=True)
        self.tick=tick
        out=self.snapshot()
        out[1]=float(self.floor_touch)
        return out

    def packet(self,raw):
        cmd = np.frombuffer(raw,dtype='<f4')
        # Live pair/triple packets advance exactly one tick. Their sequence
        # number may exceed 780 when the player waits after the whistle.
        # Keep the bound for commands that advance to an absolute time.
        if cmd.size<2 or not np.isfinite(cmd).all() or cmd[1]<0:
            raise ValueError('Malformed or nonfinite request')
        if cmd[0]!=4 and cmd[1]>780:
            raise ValueError(f'Invalid absolute tick {cmd[1]} for op {cmd[0]}')
        if cmd[0] in (6,7):
            if not hasattr(self,'recoveries'):
                from recovery import RecoveryPool
                self.recoveries=RecoveryPool(self.net)
            if cmd[0]==7:
                return self.recoveries.batch(cmd[1:].reshape(-1,7+2*WIDTH))
            return self.recoveries.update(cmd)
        if cmd[0]==5:
            if not hasattr(self,'receiver'):
                self.receiver=Pair(self.net,world(2,knee_pads))
            return self.receiver.secure(cmd)
        if cmd[0] in (3,4):
            if int(cmd[12]) & 65536:
                if not hasattr(self,'triple'):
                    from triple import Triple
                    self.triple=Triple(self.net)
                solver=self.triple
            else:
                from single import Single
                match=bool(cmd[9])
                if not hasattr(self,'singles'):
                    self.singles={}
                if match not in self.singles:
                    self.singles[match]=Single(self.net,match=match)
                solver=self.singles[match]
            reply=solver.update(cmd)
            # Legacy probes and missed tackles keep the original packet size.
            if cmd[9]>=2 and reply[0]>=0:
                return np.concatenate((reply,solver.equipment.impulse.ravel()))
            return reply
        if cmd[0]==2:
            if self.disabled[0]:
                raise ValueError("Cannot resume a passive runner")
            self.guide_stride(cmd[HEADER:].reshape(2,WIDTH),cmd[4:6])
            result = self.advance(int(cmd[1]),cmd[2:4])
            return np.concatenate((result,self.balance.astype('<f4')))
        if cmd[0]:
            self.reset(cmd[HEADER:].reshape(2,2,WIDTH),cmd[4:8].reshape(2,2),cmd[8],bool(cmd[9]),cmd[10:12])
        self.ko = bool(cmd[12])
        return self.advance(int(cmd[1]),cmd[2:4])


@contextmanager
def packet_listener(path):
    if os.name == 'nt':
        from multiprocessing.connection import Listener
        with Listener(str(path), family='AF_PIPE') as listener:
            yield listener.accept
    else:
        with socket.socket(socket.AF_UNIX,socket.SOCK_SEQPACKET) as server:
            server.bind(str(path))
            server.listen(1)
            yield lambda: server.accept()[0]


def warm_pair(cuda, profile_dir=None):
    from accelerated import accelerate
    net = engine(cuda, profile_dir)
    pair = Pair(net if profile_dir is not None else accelerate(net))
    seed = np.zeros((2,2,WIDTH))
    seed[...,2] = 1.05
    seed[:,1,0] = 1.
    seed[...,6::4] = 1.
    pair.reset(seed,np.zeros((2,2)),1/60,False,np.array([1.,0.]))
    warmup = pair.advance(4,np.array([1,10]))
    if not np.isfinite(warmup).all():
        raise RuntimeError('Invalid SOMA warmup pose')
    verified = 0
    if profile_dir is not None:
        from cuda_check import verify_backend
        count = verify_backend(net, pair.calls, cuda)
        # The engine uses the sign to distinguish CPU and CUDA acknowledgements.
        verified = count if cuda else -count
        pair.net = accelerate(net)
    return pair, verified


def prepare_pair(cuda, verify):
    if not verify:
        return warm_pair(cuda)
    from tempfile import TemporaryDirectory
    with TemporaryDirectory(prefix='RushyardSOMA-', ignore_cleanup_errors=True) as folder:
        return warm_pair(cuda, Path(folder))


def serve(path,cuda,possession=False,require_cuda=False,verify=False):
    if require_cuda and not cuda:
        raise ValueError('CUDA requested in CPU mode')
    try:
        pair, verified = prepare_pair(cuda, verify or require_cuda)
    except Exception as exc:
        if not cuda or require_cuda:
            raise
        print('SOMA CUDA unavailable, using CPU:', str(exc)[:300], flush=True)
    else:
        return serve_ready(path, pair, verified, possession)
    # Release any failed CUDA session before allocating the CPU session.
    pair, verified = prepare_pair(False, verify)
    return serve_ready(path, pair, verified, possession)


class JointInference:
    """Optional CPU experiment for one pair and one independent batch.

    A controller can skip a neural decision on any step. Both lanes must
    signal completion even on a skipped decision or a failed simulation.
    Never wait for input from a later game tick.
    """
    def __init__(self, net):
        self.net = net
        self.main = get_ident()
        self.active = False
        self.merged = 0

    def run(self, keys, feed):
        if not self.active or keys != ['joint_pos_targets']:
            return self.net.run(keys, feed)
        if get_ident() != self.main:
            self.request.set_result(feed)
            reply = self.answer.result()
            return [reply] if reply is not None else self.net.run(keys, feed)
        extra = self.request.result()
        if extra is None:
            return self.net.run(keys, feed)
        split = len(feed['current_ground_heights'])
        combined = {key: np.concatenate((row, extra[key])) for key, row in feed.items()}
        result = self.net.run(keys, combined)[0]
        self.answer.set_result(result[split:])
        self.merged += 1
        return [result[:split]]

    def rise(self, pool, rows):
        try:
            return pool.batch(rows)
        finally:
            if not self.request.done():
                self.request.set_result(None)


def paired_step(pair, raw, executor, write):
    """Op 9 carries an established contact and independent rises."""
    cmd = np.frombuffer(raw,dtype='<f4')
    if cmd.size < 14 or not np.isfinite(cmd).all():
        raise ValueError("invalid contact header")
    split = (1+(537 if int(cmd[13]) & 65536 else 361))*4
    if not (split+4 < len(raw) <= split+4+16*181*4) or (len(raw)-split-4)%(181*4):
        raise ValueError("invalid parallel packet length")
    if cmd[1]!=4 or cmd[split//4]!=7:
        raise ValueError("expected continuing pair and recoveries")
    rows = cmd[split//4+1:].reshape(-1,181)
    for row in rows:
        sim = pair.recoveries.active.get(int(row[1]))
        if row[0]!=6 or row[2]!=0 or sim is None or sim.phase<9 or not sim.landing.active[0]:
            raise ValueError("recovery needs a current launch or tracking pose")
    # Only this thread writes the pipe. Always join before a session reset,
    # including on disconnect. Never queue a second pending batch.
    joint = pair.net if isinstance(pair.net, JointInference) else None
    if joint:
        joint.request, joint.answer = Future(), Future()
        joint.active = True
        result = executor.submit(joint.rise, pair.recoveries, rows)
    else:
        result = executor.submit(pair.recoveries.batch, rows)
    try:
        state = pair.packet(raw[4:split])
        write(state.tobytes())
    finally:
        if joint:
            joint.active = False
            if not joint.answer.done():
                joint.answer.set_result(None)
        recovery = result.result()
    write(recovery.tobytes())
    return state


def serve_ready(path, pair, verified, possession):
    # Compile both collision profiles before the time-limited game socket
    # opens. Toggling between side and live views never recompiles a model.
    from single import Single
    if verified < 0 and os.getenv("RUSH_FUSE") == "1":
        pair.net = JointInference(pair.net)
        print("Experimental combined inference enabled", flush=True)
    pair.singles={match:Single(pair.net,match=match) for match in (False,True)}
    from fast_scan import scan_pairs
    print('SOMA native scan', bool(scan_pairs), flush=True)
    from triple import Triple
    pair.triple=Triple(pair.net)
    pair.triple.warm()
    from recovery import RecoveryPool
    pair.recoveries=RecoveryPool(pair.net, reserve=16 if possession else 2)
    print("SOMA native recovery", bool(pair.recoveries.native), flush=True)
    if possession:
        pair.receiver=Pair(pair.net,world(2,knee_pads))
    with packet_listener(path) as accept, ThreadPoolExecutor(max_workers=1,thread_name_prefix='rise') as executor:
        print('READY',flush=True)
        profile = os.getenv('RUSH_WORKER_TIMING') == '1'
        # Keep the warmed worker alive if the game retires a connection.
        # Reset sequence-dependent state before the next practice snap.
        while True:
            try:
                with accept() as conn:
                    read = conn.recv_bytes if os.name == 'nt' else conn.recv
                    write = conn.send_bytes if os.name == 'nt' else conn.sendall
                    while raw:=read(16384):
                        t = time.perf_counter()
                        cmd = np.frombuffer(raw,dtype='<f4')
                        if verified and cmd.size==2 and cmd[0]==8 and (cmd[1] in (1,2) or (verified<0 and cmd[1] in (3,4))):
                            write(np.array([8,cmd[1],verified],dtype='<f4').tobytes())
                            continue
                        if not cmd.size:
                            raise ValueError("empty command")
                        op = int(cmd[0])
                        if op==9:
                            if verified>=0:
                                raise ValueError("parallel processing requires CPU inference")
                            out = paired_step(pair,raw,executor,write)
                        else:
                            out = pair.packet(raw)
                            write(out.tobytes())
                        if profile:
                            if op==9 and isinstance(pair.net,JointInference):
                                print("Merged decisions",pair.net.merged,flush=True)
                            if op in (7,9):
                                start = (539 if int(cmd[13]) & 65536 else 363) if op==9 else 1
                                rows=cmd[start:].reshape(-1,181)
                                print("Rise batch", len(rows), "light", int(np.sum((rows[:,6]==-1)|(rows[:,6]==-3))),
                                      "background", int(np.sum(rows[:,6]==-3)),
                                      "animation permits", int(np.sum(rows[:,6]==-4)),
                                      "impact", int(np.sum(rows[:,6]==-2)), flush=True)
                            print('SOMA timing', op, len(out) if op==7 else 1,
                                  round(1000*(time.perf_counter()-t),3), flush=True)
                        if out.ndim==1 and out.size>=180 and out[0]%10==0:
                            print('PAIR',out[:6],out[8],out[8+WIDTH],'ms',round(1000*(time.perf_counter()-t),2),flush=True)
            except (EOFError, OSError, ValueError, RuntimeError, AssertionError) as exc:
                print("SOMA session closed", type(exc).__name__, str(exc)[:300], flush=True)
            for sim in pair.singles.values():
                sim.resumed=False
                if hasattr(sim,'air'):
                    sim.air.last.fill(0)
            pool=pair.recoveries
            pool.free.extend(pool.active.values())
            pool.active.clear()


if __name__=='__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('socket',type=Path)
    parser.add_argument('--cpu',action='store_true')
    parser.add_argument('--require-cuda',action='store_true')
    parser.add_argument('--verify',action='store_true',help='verify the requested backend during warmup')
    parser.add_argument('--possession',action='store_true')
    args = parser.parse_args()
    if args.cpu and args.require_cuda:
        parser.error('--cpu and --require-cuda are mutually exclusive')
    serve(args.socket,not args.cpu,args.possession,args.require_cuda,verify=args.verify)
