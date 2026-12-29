"""Measure short, paired counterfactual pushes with the anatomical tracker in MuJoCo.
Launch through ProtoMotions' normal bundle loader. Only the evaluation loop changes.
"""
import os
from pathlib import Path
import numpy as np
import torch
from protomotions.agents.evaluators.base_evaluator import BaseEvaluator
from protomotions.inference_agent import main

# Frames include different swing and support phases. Last jog is unseen by training.
starts = [(1,42),(1,48),(1,54),(1,60),(1,66),(1,72),(0,96),(6,55),(2,34),(1,80)]
parts = 'Hips Neck1 Head LeftFoot RightFoot LeftHand RightHand LeftLeg RightLeg Chest'.split()

@torch.no_grad()
def sweep(ev):
    ev.agent.eval()
    ev._disable_perturbations()
    sim = ev.env.simulator
    model, data = sim.model, sim.data
    ids = [model.body(name).id for name in parts]
    output = Path(os.environ['TRIALS'])
    output.mkdir(parents=True, exist_ok=True)
    assert abs(ev.env.dt-1/30)<1e-6
    for index,(clip,frame) in enumerate(starts):
        if index % int(os.getenv('WORKERS',1)) != int(os.getenv('WORKER',0)):
            continue
        def rollout(force, site):
            # Same reset and seed for every direction. Rotate vectors into local
            # forward/right once at impact, leaving the subsequent yaw observable.
            torch.manual_seed(128+index)
            np.random.seed(128+index)
            data.xfrc_applied.fill(0)
            ev.motion_manager.set_assignment(torch.tensor([clip]),torch.tensor([(frame-4)/30]))
            obs,_ = ev.env.reset(sample_flat=True,disable_motion_resample=True)
            ev.agent.model.reset_rollout_context(env_ids=torch.tensor([0]))
            poses=[]
            for t in range(-4,18):
                ev.agent.pre_collect_step(t+4)
                action = ev._policy_action(ev.agent.obs_dict_to_tensordict(ev.agent.add_agent_info_to_obs(obs)))
                if t==0:
                    right = data.xpos[ids[8],:2]-data.xpos[ids[7],:2]
                    right /= np.linalg.norm(right)
                    basis = np.array([[-right[1],right[0]],right])
                    base = data.xpos[ids[0],:2].copy()
                if t>=0:
                    data.xfrc_applied[ids[site],:2] = force@basis if t<3 else 0.
                obs,_,done,_,_ = ev.env.step(action)
                if t>=0:
                    xyz=data.xpos[ids].copy()
                    xyz[:,:2]=(xyz[:,:2]-base)@basis.T
                    poses.append(xyz)
                    if bool(done.item()): break
            return np.array(poses)
        base = rollout(np.zeros(2),0)
        assert base.shape==(18,len(parts),3),base.shape
        print('START',index,base[0,0],base[-1,0],base[0,3:5],flush=True)
        params,clips=[],[]
        # 3 control frames of horizontal load, 22 / 52 / 86 N s.
        for site in (0,9):
            for newtons in (220,520,860):
                for a in range(12):
                    angle = (a+(index%3)/3)*np.pi/6
                    force = np.array([np.cos(angle),np.sin(angle)])*newtons
                    traj = rollout(force,site)
                    params.append([*force,site])
                    clips.append(np.pad(traj,((0,18-len(traj)),(0,0),(0,0)),constant_values=np.nan))
                print('Measured',index,site,newtons,flush=True)
        np.savez_compressed(output/f'push{index}.npz',reference=base,params=params,trials=clips)
        data.xfrc_applied.fill(0)

if __name__=='__main__':
    BaseEvaluator.simple_test_policy=sweep
    main()
