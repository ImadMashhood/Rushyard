"""Offline Kimodo experiment. Condition on 17 game poses, without an LLM."""
import sys
from pathlib import Path
import numpy as np
from scipy.spatial.transform import Rotation, Slerp
from scipy.interpolate import CubicSpline
from samples import load,PARENTS
import os,torch,kimodo
class Silent(torch.nn.Module):
    def forward(self,texts):
        assert not any(texts)
        return torch.zeros(len(texts),1,4096,device="cuda"), [0]*len(texts)
model=kimodo.load_model('Kimodo-SOMA-RP-v1.2',device='cuda',text_encoder=Silent())

from kimodo.constraints import FullBodyConstraintSet
from kimodo.motion_rep.feature_utils import compute_heading_angle
from kimodo.skeleton.kinematics import joints_from_global_rots
sk=model.skeleton
# UE field (forward, left, up) to SOMA (left, up, forward).
axes=np.eye(3)[[1,2,0]]
idx=[0,1,3,4,6,10,16,11,17,12,18,13,19,22,26,23,27,24,28,25,29]
bind=Rotation.from_euler('x',np.array([0.]*7+[-1.34,1.34,-1.50,1.50,-1.50,1.50]+[0.]*8)[:,None]).as_matrix()
def tensor(x):
    return torch.as_tensor(x,dtype=torch.float32,device='cuda')
@torch.inference_mode()
def generate(take,i):
    p,q=take['pos'],take['quat']
    key=np.unique(np.r_[np.arange(0,76,5),round(take['event']/2)])
    origin=p[0,0]*[1,1,0]
    r=Rotation.from_quat(q.reshape(-1,4)).as_matrix().reshape(151,21,3,3)
    rot=np.zeros((len(key),30,3,3))
    rot[:,idx]=axes @ (r[2*key]@bind) @ axes.T
    for j,parent in enumerate(sk.joint_parents.tolist()):
        if j not in idx: rot[:,j]=rot[:,parent]
    root=tensor((p[2*key,0]-origin)@axes.T)
    rots=tensor(rot)
    points=joints_from_global_rots(rots,root,sk)
    cond=FullBodyConstraintSet(sk,torch.tensor(key,device='cuda'),points,rots)
    torch.manual_seed(820+i)
    out=model('',76,40,num_samples=1,constraint_lst=[cond],cfg_weight=[0.,1.8],
              first_heading_angle=compute_heading_angle(points,sk)[0],
              post_processing=True,return_numpy=True)
    # Back to the game bind. Reconstruct positions with the game's actual link lengths.
    key77=[sk.somaskel77.bone_index[sk.bone_order_names[j]] for j in idx]
    g=axes.T@out['global_rot_mats'][0,:,key77].swapaxes(0,1)@axes@bind.transpose(0,2,1)
    t=np.arange(151)/2
    new=np.stack([Slerp(np.arange(76),Rotation.from_matrix(x))(t).as_matrix() for x in g.swapaxes(0,1)],axis=1)
    result=np.zeros_like(p)
    result[:,0]=CubicSpline(np.arange(76),out['root_positions'][0]@axes,axis=0)(t)+origin
    for j,a in enumerate(PARENTS[1:],1):
        bone=(r[:,a].transpose(0,2,1)@(p[:,j]-p[:,a])[...,None])
        result[:,j]=result[:,a]+(new[:,a]@bone).squeeze(-1)
    assert np.isfinite(result).all()
    print('take',i,'median difference',np.median(np.linalg.norm(result-p,axis=-1)),flush=True)
    np.savez(Path(sys.argv[1])/f'{tag}-kim{i}.npz',pos=result,rot=new)
tag=sys.argv[2] if len(sys.argv)>2 else 'A'
for i,take in enumerate(load(sys.argv[1],tag)):
    generate(take,i)
