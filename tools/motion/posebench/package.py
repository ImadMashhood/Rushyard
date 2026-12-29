"""Build portable pose comparisons, preserving ball paths and each clip's event frame."""
from pathlib import Path
import sys, json, base64
import numpy as np
from scipy.spatial.transform import Rotation
from samples import load,PARENTS

directory=Path(sys.argv[1])
cases=[]
def rotations(x):
    return Rotation.from_quat(x['quat'].reshape(-1,4)).as_matrix().reshape(-1,21,3,3)

def generated(take,i,tag):
    gen=np.load(directory/f'{tag}-kim{i}.npz')
    r=gen['rot']
    return dict(take,pos=gen['pos'],quat=Rotation.from_matrix(r.reshape(-1,3,3)).as_quat().reshape(-1,21,4),phys=take['phys']*0)

def combine(live,i):
    # Offline motion study only. Preserve the in-engine root path, stance feet,
    # the ball arm and catch window. Fade to the live solver at contact.
    k=generated(live,i,'L')
    a=rotations(live)
    b=rotations(k)
    delta=Rotation.from_matrix((b@a.transpose(0,1,3,2)).reshape(-1,3,3)).as_rotvec().reshape(-1,21,3)
    p=live['pos']
    weights=np.ones((len(p),21))*.58
    weights[:,:3]=0
    weights[:,6:13:2]=0 # throwing / carry arm
    for n in [0,1]:
        clearance=np.minimum(p[:,19+n,2],p[:,23+n,2])
        weights[:,13+n::2]*=np.clip((clearance[:,None]-.04)/.16,0,1)
    if i in [2,3,4]:
        weights[:,:13]*=np.clip((abs(np.arange(len(p))-live['event'])[:,None]-16)/12,0,1)
    weights*=1-live['phys'][:,None]
    weights*=np.minimum(1,.22/np.maximum(.001,np.linalg.norm(delta,axis=2)))
    mixed=Rotation.from_rotvec((delta*weights[:,:,None]).reshape(-1,3)).as_matrix().reshape(a.shape)@a
    result=p.copy()
    for j,h in enumerate(PARENTS[1:],1):
        local=a[:,h].transpose(0,2,1)@(p[:,j]-p[:,h])[...,None]
        result[:,j]=result[:,h]+(mixed[:,h]@local).squeeze(-1)
    return dict(live,pos=result,quat=Rotation.from_matrix(mixed.reshape(-1,3,3)).as_quat().reshape(-1,21,4))

def pack(t):
    origin=t['pos'][t['event'],0]*[1,1,0]
    data=np.column_stack(((t['pos']-origin).reshape(-1,75),t['quat'].reshape(-1,84),
                          t['ball']-origin,t['phys'])).astype('<f4')
    assert np.isfinite(data).all() and data.shape==(151,163)
    return dict(event=t['event'],frames=base64.b64encode(data.tobytes()).decode())
for i,(a,c,l) in enumerate(zip(*(load(directory,x) for x in 'ACL'))):
    takes=[a,generated(a,i,'A'),c,combine(l,i),l]
    cases.append(list(map(pack,takes)))
    print(i,'event',l['event'],'weight',l['phys'].max(),'foot height',l['pos'][l['event'],[19,20,23,24],2].round(2))
out=Path('docs/animation-lab.html')
ui=Path(__file__).with_name('lab.html').read_text()
out.write_text(ui.replace('/*DATA*/',(directory/'mesh.js').read_text()+'const trials='+json.dumps(cases)+';const parents='+json.dumps(PARENTS)+';').replace('/*VIEW*/',(directory/'view.js').read_text()))
