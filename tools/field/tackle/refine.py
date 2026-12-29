"""Simulation-in-the-loop motor calibration. Uses only pre-contact UE frames."""
import json,sys,time
from pathlib import Path
import numpy as np
from field import engine
from single import Single
from defender import Defender, JOINTS, RELEASE, observe
from entries import TRAIN,HOLDOUT

class Lab:
    def __init__(self,folder):
        self.entries={lane:np.load(folder/f'{lane}.npy') for lane in TRAIN+HOLDOUT}
        self.sim=Single(engine(True),active_landing=False)
        self.actor=Defender(RELEASE/'initial.npz')
        self.goal=np.load(RELEASE/'initial.npz')['goal']
        self.n=0

    def run(self,lane,gains,trace=False):
        s=self.sim
        s.defender=self.actor if gains is not None else None
        if s.defender is not None:s.defender.gains=gains
        cmd=self.entries[lane]
        pose=cmd[13:].reshape(2,2,87)
        assert s.probe(pose,cmd[4:8].reshape(2,2),cmd[8])
        origin=s.d.xpos[1].copy()
        errors=[]; reach=[]; both=0; peak=0.
        self.n+=1
        for t in range(50):
            if s.recovering:break # The recovery guide needs live UE gait.
            s.step_live(pose[1],False)
            x=s.d.xpos
            if t<12:
                obs=observe(x[53+JOINTS],x[1],t/60,self.actor.vertical)
                diff=obs[:,[5,6,7,8,9,10,11,4]]-self.goal[t]
                errors.append(np.sqrt((diff**2).mean()))
                dist=np.linalg.norm(x[[80,90]][:,None]-x[[1,7,10,40,48]],axis=2).min(1)
                reach.append(dist.mean())
                both+=int(len(s.grips)==2)
                peak=max(peak,np.linalg.norm(s.d.qvel[64:]))
            if s.downed[0]<999 or (s.downed[1]<999 and not trace):break
        e=float(np.mean(errors));r=float(np.mean(reach))
        # Score what the defender can influence while still powered. Reward
        # actual grip duration, effective use of both arms and controlled entry.
        live=min(12,t+1)
        g=min(s.grip_steps/96,1.)
        score=-2.5*e-1.3*r+.28*g+.18*both/12+.16*live/12-.002*max(0,peak-40)
        return dict(lane=lane,score=round(float(score),5),pose=round(e,5),reach=round(r,5),
                    grip=int(s.grip_steps),both=both,active=live,
                    progress=round(float(s.d.xpos[1,0]-origin[0]),4),ticks=t+1)

    def batch(self,lanes,gains):
        rows=[self.run(a,gains) for a in lanes]
        return rows,float(np.mean([r['score'] for r in rows]))

def train(folder):
    start=time.monotonic()
    lab=Lab(folder)
    mean=lab.actor.gains.copy()
    rng=np.random.default_rng(314)
    scale=np.array([.18,.32,.38,.38,.10,.2])
    bounds=[[.27,-.7,-.45,-.58,0.,-.35],[.94,.75,.9,.95,.35,.65]]
    history=[]
    def report(label,lanes,g):
        rows,score=lab.batch(lanes,g)
        print(label,lab.n,round(time.monotonic()-start,1),round(score,3),
              np.round([np.mean([r[k] for r in rows]) for k in ['pose','reach','grip','both']],3),flush=True)
        history.append(dict(test=label,score=score,lanes=rows,gains=None if g is None else g.tolist()))
        return score
    report('original',TRAIN,None)
    best=report('imitation',TRAIN,mean)
    winner=mean.copy()
    for i in range(5):
        group=rng.permutation(TRAIN)[:4]
        noise=rng.normal(size=(4,6))
        pop=np.clip(mean+np.vstack([noise,-noise])*scale,*bounds)
        scores=np.array([lab.batch(group,g)[1] for g in pop])
        elite=pop[scores.argsort()[-3:]]
        mean=.20*mean+.80*elite.mean(0)
        scale*=.79
        for tag,candidate in [('center',mean),('top',elite[-1])]:
            score=report(f'{tag}-{i+1}',TRAIN,candidate)
            if score>best:winner,best=candidate.copy(),score
    with np.load(RELEASE/'initial.npz') as data:
        np.savez_compressed(RELEASE/'wrap.npz',**{k:data[k] for k in ('mean','scale','W')},gains=winner)
    print('winner',winner)
    report('unseen-original',HOLDOUT,None)
    report('unseen-wrap',HOLDOUT,winner)
    (RELEASE/'simulation.json').write_text(json.dumps(dict(episodes=lab.n,history=history),indent=2)+'\n')

if __name__=='__main__':train(Path(sys.argv[1]))
