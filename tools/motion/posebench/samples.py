"""Load same-tick field coordinates from -PoseBench fixed 60 Hz trials."""
from pathlib import Path
import numpy as np

# compact welded joints, grip points and heel markers
PARENTS = [-1,0,1,2,3,2,2,5,6,7,8,9,10,0,0,13,14,15,16,17,18,11,12,17,18]
ACTORS=[0,0,0,1,1,3]
EVENTS=[91,91,102,193,149,58]

def load(directory,tag):
    if tag=='A':
        with np.load(Path(__file__).with_name('reference.npz')) as data:
            for i in range(6):
                take={k[2:]:data[k] for k in data.files if k.startswith(f'{i}_')}
                for k in ['event','start']:
                    take[k]=int(take[k])
                yield take
        return
    rigs,balls={},{}
    for file in Path(directory).glob(tag+'-*.log'):
        for line in file.open(errors='ignore'):
            if 'BenchRig,' in line:
                row=np.fromstring(line.split('BenchRig,')[1],sep=',')
                i,f,a=map(int,row[:3])
                if a==ACTORS[i]:
                    rigs[i,f]=row[3:]
            if 'BenchBall,' in line:
                row=np.fromstring(line.split('BenchBall,')[1],sep=',')
                balls[int(row[0]),int(row[1])]=row[2:]
    for i,e in enumerate(EVENTS):
        start=max(6,e-70)
        frames=range(start,start+151)
        r=np.stack([rigs[i,f] for f in frames])
        joints=r[:,1:148].reshape(-1,21,7)
        ball=np.stack([balls[i,f] for f in frames])
        event=np.where(ball[:,3]>=3)[0][0] if i in (3,4) else e-start
        yield dict(pos=np.concatenate((joints[:,:,:3],r[:,148:].reshape(-1,4,3)),axis=1),
                   quat=joints[:,:,3:],phys=r[:,0],ball=ball[:,:3],event=int(event),start=start)
