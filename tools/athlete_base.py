"""Load the CC0 MakeHuman vertex set, morphs and bind data without the MPFB addon."""
from pathlib import Path
import json,gzip,numpy as np,os
root=Path(__file__).resolve().parents[1]
src=Path(os.environ.get('MPFB_DATA',str(root/'art/pro/base')))
v=[];uv=[];f=[];groups={}; group=''
for line in (src/'3dobjs/base.obj').read_text().splitlines():
 a=line.split()
 if not a:continue
 if a[0]=='v':v.append(list(map(float,a[1:4])))
 if a[0]=='vt':uv.append(list(map(float,a[1:3])))
 if a[0]=='g':group=a[1];groups[group]=set()
 if a[0]=='f':
  poly=[tuple(int(i)-1 for i in vert.split('/')[:2]) for vert in a[1:]]
  groups[group].update(i for i,j in poly)
  if group=='body':f.append(poly)
v=np.array(v)
for target,w in [('african-male-young',.68),('caucasian-male-young',.32),('universal-male-young-maxmuscle-averageweight',.71),('universal-male-young-maxmuscle-maxweight',.29),('proportions/male-young-maxmuscle-averageweight-idealproportions',.55)]:
 with gzip.open(src/f'targets/macrodetails/{target}.target.gz','rt') as h:
  d=np.loadtxt(h);v[d[:,0].astype(int)]+=d[:,1:]*w
v=v[:,[2,0,1]]
v[:,2]-=v[list(groups['body']),2].min();v*=1.888/v[list(groups['body']),2].max()
rig=json.loads((src/'rigs/standard/rig.mixamo.json').read_text())['bones']
weights=json.loads((src/'rigs/standard/weights.mixamo.json').read_text())['weights']
def center(j):
 if 'cube_name' in j:return v[list(groups[j['cube_name']])].mean(0)
 if 'vertex_indices' in j:return v[j['vertex_indices']].mean(0)
 return v[j['vertex_index']]
pts={k[10:]:center(j['head']) for k,j in rig.items()}
if __name__=='__main__':
 for k,j in pts.items():
  if 'Right' not in k and 'Hand' not in k: print(k,j.round(3))
 print('hand',pts['LeftHand'])
 for h in np.arange(.1,1.91,.1):
  p=v[list(groups['body'])];p=p[np.abs(p[:,2]-h)<.028]
  if len(p):print(round(h,1),p.min(0).round(3),p.max(0).round(3))
