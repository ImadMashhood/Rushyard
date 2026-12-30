"""Double Trouble. Three SOMA skeletons share the turf, collision and tick.

The original contact packet is followed by velocity, older pose and last pose
of the low defender. Only command 3 reads the entry kinematics. Command 4
continues the same simulation, including through the whistle and get-ups.
"""
import os
import mujoco as mj
import numpy as np
from scipy.spatial.transform import Rotation as Rot

from contact import Pair, coordinates, HEADER, WIDTH, INDEX, TRIO_OFFSET
from field import world
from landing import Landing, tone
from rise import Rise
from single import pads
from equipment import Equipment

TRIPLE = 1 << 16
EXTRA = HEADER + 4*WIDTH
FRAME = EXTRA + 2 + 2*WIDTH
DOWN_PARTS = frozenset((1,4,7,10,17,40,41,48,49))


def uniforms(root):
    pads(root,True)
    # Bit 1 is the skeleton, 8 is turf. Each kit sees both other kits.
    actors=(2,4,16)
    for g in root.iter('geom'):
        name=g.get('name','')
        if name.endswith(('_kit','_knee')):
            mask=actors[int(name[1])]
            g.set('contype',str(mask))
            g.set('conaffinity',str((sum(actors)^mask)|(int(g.get('conaffinity'))&8)))


class Pile(Landing):
    """Wait for load to clear, then let each athlete push up independently."""

    def __init__(self,s):
        self.ref=mj.MjData(s.m)
        self.active=np.zeros(3,bool)
        self.strength=np.ones(3)
        self.start=np.zeros((3,52))
        self.goal=np.zeros_like(self.start)
        self.correction=np.zeros_like(self.goal)
        self.turn=np.zeros(3)
        self.clear=np.zeros(3,int)
        self.rising={}
        self.tuck=0.

    def prepare(self,s):
        d=s.d
        blocked=[False]*3
        # Avoid lifting the entire pile by standing up through another torso.
        torso=d.xpos[s.orig[:,None]+[0,9]]
        for a,b in ((0,1),(0,2),(1,2)):
            gap=torso[a,:,None,:]-torso[b,None,:,:]
            overlap=(np.sum(gap[:,:,:2]**2,axis=2)<.33**2)&(abs(gap[:,:,2])<.54)
            dz=torso[a,:,2].mean()-torso[b,:,2].mean()
            if abs(dz)>.10 and np.any(overlap):
                blocked[b if dz>0 else a]=True
        for i in range(3):
            if s.downed[i]==999:
                continue
            age=s.tick-s.downed[i]
            self.clear[i]=0 if blocked[i] else self.clear[i]+1
            root=s.orig[i]
            if not self.active[i]:
                self.active[i]=True
                self.start[i]=d.qpos.reshape(3,59)[i,7:]
                self.goal[i]=self.start[i]
                self.strength[i]=tone(np.linalg.norm(s.entry_velocity[i]-d.qvel[58*i:58*i+3]))
                self.turn[i]=np.tanh(7*(d.xpos[root+32,2]-d.xpos[root+22,2]))
            delay=(188,36,68)[i]
            # An injured carrier on top must roll clear of a pinned defender.
            if i==0 and age>32 and any(blocked[1:]) and not blocked[0]:
                j=1 if blocked[1] else 2
                offset=d.xpos[root,:2]-d.xpos[s.orig[j],:2]
                axis=offset/max(.04,np.linalg.norm(offset))
                load=400*np.clip(1.4-axis@d.qvel[:2],0,1)
                d.xfrc_applied[root,:2]=load*axis
                d.xfrc_applied[root,3:5]=load*.16*np.array([-axis[1],axis[0]])
            if (i not in self.rising and age>=delay and self.clear[i]>=10
                    and abs(d.qvel[58*i+2])<1.2):
                self.rising[i]=Rise(s,i)
            if i not in self.rising:
                self.brace(s,i,age)
                continue
            rise=self.rising[i]
            rise.clearance.fill(0.)
            for j in range(3):
                if j!=i:
                    delta=d.xpos[root,:2]-d.xpos[s.orig[j],:2]
                    r=np.linalg.norm(delta)
                    if r<.98:
                        rise.clearance+=delta/max(.03,r)*min(5.,(.98-r)*12)
            if self.clear[i]>=10 or rise.stand>.75:
                rise.prepare(s,self.goal[i])


class Triple(Pair):
    def __init__(self,net):
        super().__init__(net,world(3,uniforms))
        self.equipment=Equipment(self.m,3)
        self.orig=np.array([1,54,107])
        self.ids=self.orig[:,None]+INDEX
        self.disabled=np.zeros(3,bool)
        self.live_controls=True
        self.down_part=np.isin((self.m.geom_bodyid-1)%53+1,list(DOWN_PARTS))
        self.resumed=self.recovering=False
        self.grips={}
        self.injured=1
        self.tick=0
        self.audit=bool(os.environ.get('RUSH_WRAP_AUDIT'))
        # Match the pair's neck limits and damping.
        bound=np.array([.40,.29,.38,.16,.47,.28,.34])
        for k in range(3):
            start=k*53+10
            self.m.jnt_range[start:start+7]=np.stack([-bound,bound],1)
            self.damping[k*58+15:k*58+22]=[1.5,1.6,1.7,1.4,1.8,1.8,1.9]

    def warm(self):
        # Reserve ONNX workspace for all three before the first live packet.
        mj.mj_kinematics(self.m,self.d)
        self.entry,self.reference=[x.copy() for x in self.state()[:2]]
        self.drive=np.zeros(2)
        self.calls=np.zeros(3,int)
        self.predict()

    def launch(self,cmd):
        m,d=self.m,self.d
        self.tick=self.contacts=0
        self.lean=0.
        self.calls=np.zeros(3,int)
        self.downed=np.full(3,999)
        self.disabled[:]=False
        mj.mj_resetData(m,d)
        m.actuator_gainprm[:]=self.gain
        m.actuator_biasprm[:]=self.bias
        m.dof_damping[:]=self.damping
        poses=np.empty((2,3,WIDTH))
        poses[:,:2]=cmd[HEADER:EXTRA].reshape(2,2,WIDTH)
        poses[:,2]=cmd[EXTRA+2:].reshape(2,WIDTH)
        old,new=(coordinates(p,self.limits).ravel() for p in poses)
        d.qpos[:]=new
        mj.mj_differentiatePos(m,d.qvel,max(cmd[8],.008),old,new)
        v=d.qvel.reshape(3,58)
        v[:2,:2]=cmd[4:8].reshape(2,2)
        v[2,:2]=cmd[EXTRA:EXTRA+2]
        v[:,2]=[2.8,-.6,-.6]
        v[:,3:6]=np.clip(v[:,3:6],-2.,2.)
        v[:,4]=[-10.4,3.,1.]
        v[:,6:]=np.clip(v[:,6:],-9.,9.)
        self.entry_velocity=v[:,:3].copy()
        # Resolve entry penetration before cutting the motors. The final
        # rendered pose includes cloth and pad sizes beyond the bare skeleton.
        for _ in range(3):
            mj.mj_fwdPosition(m,d)
            depth=np.zeros(3)
            overlap={}
            for c in d.contact:
                a,b=self.owner[c.geom]
                if c.dist>=-.002 or a==b:
                    continue
                if min(a,b)<0:
                    i=max(a,b)
                    depth[i]=max(depth[i],-c.dist)
                else:
                    key=(min(a,b),max(a,b))
                    if key not in overlap or c.dist<overlap[key][0]:
                        overlap[key]=(c.dist,a,b)
            if not overlap and not depth.any():
                break
            q=d.qpos.reshape(3,59)
            q[:,2]+=depth
            for dist,a,b in overlap.values():
                # Bias toward horizontal separation. No ongoing root locks.
                axis=q[b,:2]-q[a,:2]
                radius=np.linalg.norm(axis)
                if radius<.01:continue
                delta=axis/radius*min(.04,-dist*.47)
                q[a,:2]-=delta
                q[b,:2]+=delta
        mj.mj_forward(m,d)
        self.entry,self.reference=[x.copy() for x in self.state()[:2]]
        self.drive=np.zeros(2)
        self.landing=Pile(self)
        # The first substep inherits all three impulses. No pose target can
        # hold up an airborne player. Keep passive joint damping and neck tone.
        for k in range(3):
            for a,b in ((0,9),(16,52)):
                sl=slice(k*52+a,k*52+b)
                m.actuator_gainprm[sl,0]=0
                m.actuator_biasprm[sl,1]=0
                m.actuator_biasprm[sl,2]=self.bias[sl,2]*.32

    def update(self,cmd):
        if len(cmd)!=FRAME:
            raise ValueError('Invalid triple contact packet length')
        self.equipment.fit(self.m,cmd[9])
        if cmd[0]==3:
            self.launch(cmd)
        elif int(cmd[1])!=self.tick+1:
            raise ValueError('Unexpected triple contact frame')
        m,d=self.m,self.d
        d.xfrc_applied.fill(0.)
        self.landing.prepare(self)
        self.disabled[:]=~self.landing.active
        if self.tick%2==0:
            self.predict(self.landing)
        self.landing.drive(self)
        d.ctrl.reshape(3,52)[:,9:16]=np.clip(d.ctrl.reshape(3,52)[:,9:16],-.24,.24)
        subframe=1.
        # The precise whistle fraction only matters before everyone lands.
        # Once settled, batch integration up to each balance correction.
        batch=4 if np.max(self.downed)<999 else 1
        self.equipment.impulse.fill(0)
        for step in range(0,8,batch):
            if step%4==0:
                for rise in self.landing.rising.values():
                    rise.support(self)
            mj.mj_step(m,d,nstep=batch)
            if cmd[9]>=2 and batch==1:
                self.equipment.sample(m,d)
            if batch==4 or not d.ncon:
                continue
            ab=d.contact.geom[d.contact.dist<=0]
            a,b=self.owner[ab].T
            self.contacts+=np.count_nonzero((a>=0)&(b>=0)&(a!=b))
            floor=ab[(a<0)|(b<0)]
            if len(floor):
                shapes=floor.max(axis=1)
                for i in self.owner[shapes[self.down_part[shapes]]]:
                    if self.downed[i]==999:
                        self.downed[i]=self.tick
                        if i==0: subframe=(step+1)/8
        self.tick+=1
        mj.mj_forward(m,d)
        xyz=d.xpos[self.orig]
        rot=d.xquat[self.ids].reshape(-1,4)[:,[1,2,3,0]]
        solved=(Rot.from_quat(rot)*TRIO_OFFSET.inv()).as_quat().reshape(3,-1)
        bodies=np.c_[xyz,solved]
        up=d.xpos[10]-d.xpos[1]
        lean=np.degrees(np.arctan2(np.linalg.norm(up[:2]),up[2]))
        self.lean=lean
        report=1024+4096*int(self.downed[1]<999)
        if self.tick==1 or self.audit and self.tick%20==0:
            print("Triple",self.tick,"hips",xyz[:,2].round(2),"down",self.downed,
                  "rise",list(self.landing.rising),"calls",self.calls,flush=True)
        return np.r_[self.tick,subframe,report,self.calls[:2],self.contacts,
                     bodies[:2].ravel(), self.downed[0]<999,0,0,0,lean,bodies[2]].astype('<f4')
