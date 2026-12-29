"""Package the synced Unreal receiver export for offline review."""
import base64
import json
from pathlib import Path
import sys
import numpy as np
from samples import PARENTS

src=Path(__file__).resolve().parent
directory=Path(sys.argv[1])
rigs,balls={},{}
for line in (directory/'bank.log').open(errors='ignore'):
    for label,target in [('BenchRig,',rigs),('BenchBall,',balls)]:
        if label not in line: continue
        row=np.fromstring(line.split(label)[1],sep=',')
        key=tuple(map(int,row[:2]))
        if key in target: raise ValueError(('duplicate frame',label,key))
        target[key]=row[3 if target is rigs else 2:]
bank=[]
seen=set()
gaps=[]
for i in range(360):
    frames=range(-37,45)
    r=np.stack([rigs[i,f] for f in frames])
    b=np.stack([balls[i,f] for f in frames])
    assert b[37,3]==3 and b[36,3]==2, i
    joints=r[:,1:148].reshape(-1,21,7)
    pos=np.concatenate((joints[:,:,:3],r[:,148:].reshape(-1,4,3)),axis=1)
    gaps.append(np.linalg.norm(pos[37,21:23]-b[37,:3],axis=1))
    origin=pos[37,0]*[1,1,0]
    data=np.column_stack(((pos-origin).reshape(-1,75),joints[:,:,3:].reshape(-1,84),b[:,:3]-origin,r[:,0]))
    assert np.isfinite(data).all() and data.shape==(82,163)
    data*=1000
    data[:,75:159]*=32
    assert abs(data).max()<32767
    packed=np.rint(data).astype('<i2')
    # Uniqueness must survive the final solve even with the ball and marker channels removed.
    seen.add(packed[:,75:159].tobytes())
    bank.append(base64.b64encode(packed.tobytes()).decode())
assert len(seen)==360
print(len(bank),'tracks,',len(bank)*82,'frames. Largest ball-to-glove distance at contact',np.max(gaps))
out=src.parents[2]/'docs/receivers.html'
data=(directory/'athlete.js').read_text()+'const parents='+json.dumps(PARENTS)+';const bank='+json.dumps(bank)+';'
out.write_text((src/'receivers.html').read_text().replace('/*DATA*/',data).replace('/*VIEW*/',(directory/'receivers.js').read_text()))
