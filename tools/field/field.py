"""Live 7v7. The full anatomical SOMA FSQ graph sees simulated body state on every tick.
No body transform writes after initialization. All players share the same contact solver.
"""
from pathlib import Path
import os, time, sys, json, copy, struct, socket, argparse
import xml.etree.ElementTree as ET
import numpy as np
import mujoco as mj
import onnxruntime as ort
from scipy.spatial.transform import Rotation as R

CACHE=Path(os.getenv('FIELD_MODEL',Path(__file__).resolve().parents[2]/'art/Field/Controller'))
OUTPUT=Path(os.getenv('FIELD_CACHE',Path.home()/'.cache/rushyard-athlete/field'))
N=14
BONES=np.array([0,3,6,9,12,13,16,19,22,23,26,29,32,33,36,39,40,43,44,47,48,51,52])
FUTURE=np.array([1,2,5,7,12,18,25])
# QB, X, Z, RB, LG, C, RG | outside corners, deep safety, box backer, three rushers.
SPAWNS=np.array([[-1.85,0],[-.55,8],[-.6,-8],[-3.20,-.085],[0,1.55],[0,0],[0,-1.55],
                 [3.2,6.0],[3,-6.1],[10,-1.2],[5,3.7],[1.5,1.58],[1.6,.04],[1.55,-1.58]])
def world(count=N, configure=None):
    doc=ET.parse(CACHE/'one.xml').getroot()
    w=doc.find('worldbody')
    w.remove(w.find('./body[@name="projectile_0"]'))
    doc.remove(doc.find('size'))
    for node,items in [(w,w.findall('body'))]+[(doc.find(x),list(doc.find(x))) for x in ('actuator','contact')]:
        for el in items:node.remove(el)
        for i in range(count):
            for el in items:
                obj=copy.deepcopy(el)
                for sub in obj.iter():
                    for key in ('name','joint','body1','body2'):
                        if key in sub.attrib:sub.set(key,f'p{i}_'+sub.get(key))
                node.append(obj)
    if configure is not None: configure(w)
    m=mj.MjModel.from_xml_string(ET.tostring(doc,encoding='unicode'))
    assert m.nq==count*59 and m.nbody==count*53+1 and m.nu==count*52
    with np.load(CACHE/'settings.npz') as cfg:
        for k,arr in cfg.items():
            if hasattr(m.opt,k):
                setattr(m.opt,k,arr.item() if arr.ndim==0 else arr)
            elif k!='geom_friction':
                out=getattr(m,k)
                out.reshape((count,-1)+out.shape[1:])[:]=arr[:len(out)//count]
    return m

def engine(cuda, profile_dir=None):
    if cuda and os.name == 'nt':
        ort.preload_dlls()
    opt=ort.SessionOptions()
    if profile_dir is not None:
        opt.enable_profiling=True
        opt.profile_file_prefix=str(profile_dir/'soma')
    # Small contact batches compete with the game and render threads.
    opt.intra_op_num_threads=2 if os.name == 'nt' and not cuda else 3
    opt.inter_op_num_threads=1
    opt.log_severity_level=3
    providers=['CUDAExecutionProvider'] if cuda else ['CPUExecutionProvider']
    net=ort.InferenceSession(str(CACHE/'unified_pipeline.onnx'),opt,providers=providers)
    if net.get_providers()[0]!=providers[0]:
        if profile_dir is not None:
            net.end_profiling()
        raise RuntimeError(providers[0] + ' missing')
    if cuda: net.disable_fallback()
    print('ACTOR',net.get_providers()[0],flush=True)
    return net

def rot(v,c,s):
    o=v.copy()
    o[...,0]=v[...,0]*c-v[...,1]*s
    o[...,1]=v[...,0]*s+v[...,1]*c
    return o

def yaw(q,c,s):
    o=q.copy()
    o[...,0]=q[...,0]*c-q[...,1]*s
    o[...,1]=q[...,0]*s+q[...,1]*c
    o[...,2]=q[...,2]*c+q[...,3]*s
    o[...,3]=q[...,3]*c-q[...,2]*s
    return o

class Play:
    def __init__(self,net,rate=960):
        self.net=net
        self.m=m=world()
        self.d=mj.MjData(m)
        self.steps=rate//30
        assert rate==self.steps*30
        m.opt.timestep=1./rate
        mj.mj_kinematics(m,self.d)
        self.names=[m.body(int(i+1)).name[3:] for i in BONES]
        self.rest=self.d.xpos[BONES+1].copy()
        with np.load(CACHE/'seed.npz') as seed:
            j=int(seed['length_starts'][1])
            self.a={k:seed[k][j:j+110] for k in ('gts','grs','gvs','gavs','dps','dvs')}
        self.drift=self.a['gts'][86,0]-self.a['gts'][64,0]
        self.drift[2]=0
        self.body=np.arange(1,m.nbody).reshape(N,53)
        self.orig=(np.arange(N)*53+1)
        self.rigid=np.array([m.geom_bodyid[i] for i in range(m.ngeom)])
        self.owner=(self.rigid-1)//53
        self.initial_gain=m.actuator_gainprm.copy()
        self.initial_bias=m.actuator_biasprm.copy()
        self.postures()
        self.reset()
    def postures(self):
        # Shape *goals* with joint-space reaching. The live simulation only receives
        # actor outputs. Never write target limbs back into simulated body transforms.
        one=mj.MjModel.from_xml_path(str(CACHE/'one.xml'))
        d=mj.MjData(one)
        self.custom={}
        for key in ('carry','guard','exchange','snap'):
            self.custom[key]={}
            a={k:v.copy() for k,v in self.a.items()}
            if key=='carry':
                a['dps'][:,19:26]=[.38,.03,-.95,2.43,.44,-.31,.25]
            elif key=='guard':
                a['dps'][:,19:26]=[-.4,.12,-.55,1.35,.10,-.1,.05]
                a['dps'][:,29:36]=[.4,-.12,.55,-1.35,0,-.1,.06]
            elif key=='snap':
                stance=np.load(Path(__file__).resolve().parents[2]/'art/Field/stance.npy')
                a['dps'][:]=stance[7:]
                a['gts'][:,0]=stance[:3]
                a['grs'][:,0]=np.roll(stance[3:7],-1)
            else:
                a['dps'][:,19:26]=[.34,.06,-1.1,1.94,.06,-.21,.1]
                a['dps'][:,29:36]=[-.34,-.06,1.1,-1.94,-.06,-.21,-.1]
            for i in range(len(a['dps'])):
                d.qpos[:3]=a['gts'][i,0]
                d.qpos[3:7]=a['grs'][i,0,[3,0,1,2]]
                d.qpos[7:59]=a['dps'][i]
                mj.mj_kinematics(one,d)
                a['gts'][i]=d.xpos[1:54]
                a['grs'][i]=d.xquat[1:54][:,[1,2,3,0]]
            a['gvs']=np.gradient(a['gts'],axis=0)*30.
            self.custom[key]=a
    def reset(self,lane=1):
        self.t=0
        self.lane=lane
        self.free=False
        self.steer=0
        self.down=-1
        self.heading=np.array([0,.11,-.12,-.53,.02,0,-.02,-1.48,1.37,2.99,-2.16,3.13,3.14,3.15])
        self.start=np.array([0,8,13,7,10,6,14,5,2,-6,6,11,13,9])
        self.origin=SPAWNS.copy()
        self.heading[3]=-.39*lane
        self.origin[3,1]*=lane
        self.contacts={}
        self.m.actuator_gainprm[:]=self.initial_gain
        self.m.actuator_biasprm[:]=self.initial_bias
        d=self.d
        mj.mj_resetData(self.m,d)
        self.phase=self.start.clip(0)
        self.anchor=self.origin.copy()
        pos,q,vel,omega,ix=self.targets(np.array([0]))
        qp=d.qpos.reshape(N,59)
        qp[:,:3]=pos[:,0,0]
        qp[:,3:7]=q[:,0,0][:,[3,0,1,2]]
        qp[:,7:]=self.a['dps'][ix[:,0]]
        qp[0,7:]=self.custom['exchange']['dps'][0]
        qp[5,7:]=self.custom['snap']['dps'][0]
        v=d.qvel.reshape(N,58)
        v[:,:3]=vel[:,0,0]
        v[:,3:6]=R.from_quat(q[:,0,0]).inv().apply(omega[:,0,0])
        v[:,6:]=self.a['dvs'][ix[:,0]]
        mj.mj_forward(self.m,d)
    def frame(self,t):
        cycle=np.maximum(0,(t-64)//22)
        k=t-cycle*22
        p=self.a['gts'][k].copy()
        p+=cycle[...,None,None]*self.drift
        return k,p
    def targets(self,fut):
        h=self.heading[:,None,None]
        tm=self.phase[:,None]+fut
        ix,p=self.frame(tm)
        _,now=self.frame(self.phase)
        p[...,:2]-=now[:,None,0:1,:2]
        c,s=np.cos(h),np.sin(h)
        p=rot(p,c,s)
        p[...,:2]+=self.anchor[:,None,None,:]
        q=yaw(self.a['grs'][ix],np.cos(.5*h),np.sin(.5*h))
        v=rot(self.a['gvs'][ix],c,s)
        w=rot(self.a['gavs'][ix],c,s)
        times=self.t+fut
        for idx,key,weight in [(3,'carry',np.clip((times-19)/12,0,1)),
                    (0,'exchange',np.ones(len(fut))),
                    (5,'snap',np.clip((13-times)/10,0,1)),
                    *[(i,'guard',np.clip((times-6)/12,0,1)) for i in [4,5,6,11,12,13]]]:
            if not weight.any():continue
            a=self.custom[key]
            k=ix[idx]
            h0=self.heading[idx]
            f=weight[:,None,None]
            rel=a['gts'][k].copy()
            rel[...,:2]-=rel[:,0:1,:2]
            z=rot(rel,np.cos(h0),np.sin(h0))
            z[...,:2]+=p[idx,:,0:1,:2]
            r=yaw(a['grs'][k],np.cos(h0/2),np.sin(h0/2))
            if key=='carry':
                keep=np.ones(53,bool);keep[19:27]=False
                z[:,keep]=p[idx][:,keep];r[:,keep]=q[idx][:,keep]
                w[idx,:,19:27]*=(1-f)
                v[idx,:,19:27]+=f*(v[idx,:,:1]-v[idx,:,19:27])
            p[idx]+=f*(z-p[idx])
            r*=np.where((r*q[idx]).sum(-1,keepdims=True)<0,-1,1)
            q[idx]+=f*(r-q[idx])
            q[idx]/=np.linalg.norm(q[idx],axis=-1,keepdims=True)
        for idx in (0,4,5,6,11,12,13):
            stopped=times+self.start[idx] > (0 if idx==0 else 25)
            if stopped.any():
                k=0 if idx==0 else 16
                h0=self.heading[idx]
                a=self.custom['exchange' if idx==0 else 'guard']
                rel=a['gts'][k].copy()
                rel[:,:2]-=a['gts'][k,0,:2]
                r=rot(rel,np.cos(h0),np.sin(h0))
                r[:,:2]+=self.anchor[idx]
                p[idx,stopped]=r
                q[idx,stopped]=yaw(a['grs'][k],np.cos(h0/2),np.sin(h0/2))
                v[idx,stopped]=0
                w[idx,stopped]=0
        # Give the QB a handoff target on the runner's side, expressed as
        # a reachable displacement of the arm reference. The motor policy follows it.
        reach=np.minimum(np.clip((times-14)/14.,0,1),np.clip((47-times)/11.,0,1))
        shoulder=22 if self.lane==1 else 32
        p[0,:,shoulder+1]+=reach[:,None]*np.array([-.12,-self.lane*.085,.00])
        p[0,:,shoulder+4]+=reach[:,None]*np.array([-.23,-self.lane*.22,.02])
        return p,q,v,w,ix
    def guide(self):
        d=self.d
        pos=d.xpos[self.orig,:2]
        self.phase=(self.t+self.start).clip(0)
        self.anchor=pos.copy()
        if self.t>22:
            pursuit=pos[3]-pos[7:11]
            pursuit[:,0]+=np.clip(np.linalg.norm(pursuit,axis=1)*.62,0,4.8)
            goal=np.arctan2(pursuit[:,1],pursuit[:,0])
            desired=self.heading.copy()
            desired[7:11]=goal
            desired[3]=self.lane*(-1.02 if self.t<58 else .04)
            if self.t>38 and self.steer:desired[3]=self.steer*1.0
            desired[0]=self.lane*(-1.45 if self.t<39 else -.20)
            delta=(desired-self.heading+np.pi)%(np.pi*2)-np.pi
            self.heading+=delta.clip(-.049,.049)
    def step(self):
        self.guide()
        m,d=self.m,self.d
        pos=d.xpos[1:].reshape(N,53,3)
        vel=d.cvel[1:].reshape(N,53,6)
        v=vel[:,:,3:]+np.cross(vel[:,:,:3],pos-d.subtree_com[self.orig,None,:])
        p,q,u,w,_=self.targets(FUTURE)
        args={'current_ground_heights':np.zeros(N),'current_rigid_body_pos':pos,
              'current_rigid_body_rot':d.xquat[1:].reshape(N,53,4)[:,:,[1,2,3,0]],
              'current_rigid_body_vel':v,'current_rigid_body_ang_vel':vel[:,:,:3],
              'mimic_future_pos':p,'mimic_future_rot':q,'mimic_future_vel':u,'mimic_future_ang_vel':w}
        out=self.net.run(['joint_pos_targets'],{k:np.ascontiguousarray(x,dtype=np.float32) for k,x in args.items()})[0]
        d.ctrl[:]=out.reshape(-1)
        mj.mj_step(m,d,nstep=self.steps)
        mj.mj_fwdPosition(m,d)
        mj.mj_fwdVelocity(m,d)
        for i,j in self.owner[d.contact.geom]:
            if i!=j and min(i,j)>=0:self.contacts.setdefault(tuple(sorted((int(i),int(j)))),self.t)
        self.t+=1
    def stats(self):
        return self.d.xpos[self.orig].round(2)
    def motors_off(self):
        self.free=True
        self.m.actuator_gainprm[:]=0
        self.m.actuator_biasprm[:]=0

    def snapshot(self):
        # Contact positions/orientations (metres, wxyz) and a separate assisted ball.
        # The snap and handoff have no learned possession policy yet.
        xyz=self.d.xpos[self.body[:,BONES]]
        q=self.d.xquat[self.body[:,BONES]]
        c,qb,back=xyz[5],xyz[0],xyz[3]
        def mix(a,b,t):return a+(b-a)*np.clip(t,0,1)
        h=self.t
        snap=np.array([.40,-.06,.108])
        ball=mix(snap,qb[[10,14]].mean(0),(h-1)/10.)
        ball[2]-=.095*np.sin(np.clip((h-1)/10.,0,1)*np.pi)
        side=10 if self.lane>0 else 14
        ball=mix(ball,qb[side],(h-16)/12.)
        tuck=.48*back[10]+.18*back[9]+.34*back[3]
        tuck+=R.from_quat(q[3,3,[1,2,3,0]]).apply([.109,-.039,.038])
        ball=mix(ball,tuck,(h-28)/9.)
        hits=[(t,j) for (i,j),t in self.contacts.items() if i==3 and j>=7]
        first,other=min(hits,default=(-1,-1))
        if self.down==-1 and back[0,2]<.47:self.down=h
        done=(self.down>=0 and h>=self.down+19) or h>=182
        stage=0 if h==0 else 1 if h<11 else 2 if h<28 else 3 if h<37 else 4 if not hits else 5
        if self.down>=0:stage=6
        if self.free:stage=7
        return np.r_[h,stage,ball,first,other,len(self.contacts),done,self.lane,
                     np.linalg.norm(self.d.qvel.reshape(N,58)[3,:2]),float(not self.free),
                     np.concatenate((xyz,q),axis=2).ravel()].astype('<f4')

def serve(play,path):
    # Local lockstep. An identical request ID returns the same frame after packet loss.
    with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as sock:
        sock.bind(('127.0.0.1',0))
        port=sock.getsockname()[1]
        play.step()
        play.reset()
        path.write_text(str(port)+'\n')
        cache=None
        last=None
        while True:
            packet,addr=sock.recvfrom(100)
            if len(packet)!=20:continue
            magic,seq,cmd,lane,steer=struct.unpack('<5i',packet)
            if magic!=0x41464437:continue
            if last!=(seq,addr):
                if cmd==0:play.reset(lane)
                else:
                    play.steer=steer
                    if cmd==2:play.motors_off()
                    play.step()
                frame=play.snapshot()
                cache=struct.pack('<i',seq)+frame.tobytes()
                last=seq,addr
                if play.t%30==0 or frame[8]:
                    print('tick',play.t,'RB xyz',play.stats()[3], 'collisions',play.contacts,'phase',frame[1],flush=True)
            sock.sendto(cache,addr)

def check(play):
    first=None
    for lane in (1,-1,1):
        play.reset(lane)
        start=time.perf_counter()
        frames=[]
        for i in range(184):
            f=play.snapshot()
            frames.append(f)
            if f[8]:break
            play.step()
        print('LANE',lane,len(frames),'ms/decision',round(1000*(time.perf_counter()-start)/i,2),'contacts',play.contacts,'end',play.stats()[3],flush=True)
        frames=np.asarray(frames)
        assert np.isfinite(frames).all() and i>45
        roots=frames[:,12:].reshape(-1,N,len(BONES),7)[:,:,0,:3]
        assert (roots[37,:,2]>.58).all(), 'A player went down before the exchange'
        assert np.array_equal(frames[[0,1,11,28,37],1],[0,1,2,3,4])
        assert roots[80,3,1]*lane < -1, 'Runner did not turn the called direction'
        distance=np.linalg.norm(roots[:,7:9]-roots[:,3:4],axis=-1)
        assert (distance.min(axis=0)<distance[0]*.65).all(), 'Cornerback pursuit stalled'
        print('Nearest corner distances (m)',distance.min(axis=0).round(2),flush=True)
        if lane==1:
            if first is not None:
                print('Repeat max absolute delta',np.max(np.abs(first-frames)) if first.shape==frames.shape else 'duration changed',flush=True)
            first=frames
        OUTPUT.mkdir(parents=True,exist_ok=True)
        np.save(OUTPUT/f'check{lane}.npy',frames)
    play.reset()
    play.motors_off()
    for _ in range(36):play.step()
    print('Unpowered pelvis heights',play.stats()[:,2],flush=True)
    assert play.stats()[:,2].max()<.5

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--port-file',type=Path)
    parser.add_argument('--cpu',action='store_true')
    parser.add_argument('--hz',type=int,default=480)
    args=parser.parse_args()
    play=Play(engine(not args.cpu),args.hz)
    if args.port_file:serve(play,args.port_file)
    else:check(play)
