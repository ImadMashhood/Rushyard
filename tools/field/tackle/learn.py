"""Fit a shared left/right motor policy using film, then refine on the real pair."""
import json
import numpy as np
from scipy.optimize import least_squares
from scipy.ndimage import gaussian_filter1d
import mujoco as mj
from field import world
from defender import ROOT, RELEASE, observe, unit

FILM=ROOT/'Training/references/tackle'
# Stop before the reviewed ID switches or obscured landings.
WINDOW={'sideline':(3497,3518),'pocket':(3018,3032),'chase':(5467,5474),
        'rear':(2391,2400),'high':(5315,5325)}
GEM=np.array([0,40,41,42,12,13,14,72,73,74,67,68,69])
INITIAL=np.array([.62,0,0,0,.13,.18])

def samples():
    X=[];Y=[];Q=[];sources=[]
    m=world(1)
    d=mj.MjData(m)
    # Invert forearm and upper-arm directions on the actual SOMA joint axes.
    def inverse(target):
        seed=np.array([-.36,.89,-.54,1.1])
        def residual(angles):
            d.qpos[26:30]=angles
            mj.mj_kinematics(m,d)
            a,b,c=d.xpos[[23,24,27]]
            return np.r_[unit(b-a)-target[:3],unit(c-b)-target[3:],.135*(angles-seed)]
        return least_squares(residual,seed,bounds=m.jnt_range[20:24].T,max_nfev=25).x
    for n,(start,end) in WINDOW.items():
        f=np.load(FILM/(n+'.npz'))
        xyz=f['xyz']
        xy=f['observed']
        proj=xyz@f['K'].T
        err=np.linalg.norm(proj[...,:2]/proj[...,2:]-xy[...,:2],axis=-1)
        conf=xy[...,2].clip(0,1)
        # High confidence alone is insufficient through overlap.
        conf[(err/f['boxes'][:,:,2].T[:,:,None])>.17]=0
        conf[conf<.38]=0
        xyz=gaussian_filter1d(xyz.astype(float),.85,axis=1)
        for i,frame in enumerate(f['ids']):
            if frame<start or frame>end:continue
            if np.linalg.norm(xy[1,i,0,:2]-xy[0,i,0,:2])<27:continue
            if conf[0,i,0]==0 or conf[1,i,0]==0:continue
            age=max(0.,(frame-int(f['hit']))/30)
            # Relative camera depth is noisy. Clamp it to a reachable band.
            carrier=xyz[0,i,0].copy()
            carrier[2]=xyz[1,i,0,2]+np.clip(carrier[2]-xyz[1,i,0,2],-.55,.55)
            obs=observe(xyz[1,i,GEM],carrier,age,np.array([0.,-1.,0.]))
            for side,(arm,leg) in enumerate(((40,72),(12,67))):
                aq=conf[1,i,arm:arm+3].min()
                kq=conf[1,i,leg:leg+3].min() if n!='high' else 0.
                tq=conf[1,i,[0,3]].min()
                if n=='chase' and frame>5471:aq=0. # losing the wrap
                if not (aq or kq or tq): continue
                x=obs[side]
                X.append(x)
                Y.append(np.r_[inverse(x[5:11]) if aq else np.zeros(4),x[11],x[4]])
                Q.append([aq]*4+[kq,tq])
                sources.append((n,int(frame),side))
    X,Y,Q=map(np.array,(X,Y,Q))
    return X,Y,Q,sources

def fit():
    X,Y,Q,names=samples()
    print('Film samples by joint group, both sides')
    for name in WINDOW:
        ids=[i for i,row in enumerate(names) if row[0]==name]
        print(name,len(ids),(Q[ids]>0).sum(0)[[0,4,5]])
    assert (Q>0).sum(0).min()>=16
    # Room for shoulder movement: predict the next reliable sample within
    # 2-4 frames. Short occlusions are never used as target labels.
    future=Y.copy()
    weight=Q.copy()
    for i,(n,frame,side) in enumerate(names):
        for j in range(i+1,len(names)):
            n2,f2,s2=names[j]
            if n!=n2 or f2-frame>4:break
            if s2==side and f2-frame>=2:
                mask=Q[j]>0
                future[i,mask]=Y[j,mask]
                weight[i,mask]=Q[j,mask]
    mu=X.mean(0)
    sc=X.std(0).clip(.30,None)
    z=np.clip((X-mu)/sc,-2,2)
    A=np.column_stack((np.ones(len(X)),z,np.tanh(z)))
    W=[]
    for k in range(6):
        w=weight[:,k]
        reg=np.diag([.01]+[10.]*(A.shape[1]-1))
        W.append(np.linalg.solve(A.T@(A*w[:,None])+reg,A.T@(future[:,k]*w)))
    W=np.array(W).T
    print('motor targets',W[0].round(3))
    # A masked post-contact reference, in the shoulder frame. No inferred
    # root travel, force, grip or playback speed is used as ground truth.
    goal=[];reliability=[]
    for tick in range(30):
        a=np.exp(-.5*((X[:,0]-min(1,tick/20))/.32)**2)
        q=np.column_stack([Q[:,0]]*6+[Q[:,4],Q[:,5]])*a[:,None]
        target=X[:,[5,6,7,8,9,10,11,4]]
        goal.append((q*target).sum(0)/np.maximum(.01,q.sum(0)))
        reliability.append(q.sum(0))
    np.savez_compressed(RELEASE/'initial.npz',mean=mu,scale=sc,W=W,gains=INITIAL,
        goal=goal,reliability=reliability)
    (RELEASE/'audit.json').write_text(json.dumps([dict(play=n,frame=f,side=s,
        arm=round(float(q[0]),3),knee=round(float(q[4]),3),trunk=round(float(q[5]),3))
        for (n,f,s),q in zip(names,Q)],indent=1)+'\n')

if __name__=='__main__': fit()
