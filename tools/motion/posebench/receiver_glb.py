"""Export the offline receiver review rig and every recorded take to glTF 2."""
import base64
import json
from pathlib import Path
import struct
import numpy as np
from scipy.spatial.transform import Rotation
from samples import PARENTS

docs=Path(__file__).resolve().parents[3]/'docs'
source=(docs/'receivers.html').read_text()
athlete=json.loads(source.split('const athlete=',1)[1].split(';',1)[0])
bank=json.loads(source.split('const bank=',1)[1].split(';',1)[0])
blob=bytearray()
doc=dict(asset=dict(version="2.0",generator="Breakaway receiver lab"),scene=0,
         scenes=[dict(nodes=[0])],nodes=[],meshes=[],skins=[],animations=[],accessors=[],bufferViews=[])
def align():
    blob.extend(bytes(-len(blob)%4))
def acc(array,kind,dtype='<f4',bounds=False,normalized=False):
    align()
    arr=np.ascontiguousarray(array,dtype=dtype)
    view=len(doc['bufferViews'])
    doc['bufferViews'].append(dict(buffer=0,byteOffset=len(blob),byteLength=arr.nbytes))
    blob.extend(arr.tobytes())
    spec=dict(bufferView=view,componentType={'<f4':5126,'u1':5121,'<u4':5125}[dtype],count=len(arr),type=kind)
    if normalized: spec['normalized']=True
    if bounds:
        assert np.isfinite(arr).all()
        a=arr.reshape(len(arr),-1)
        spec.update(min=a.min(axis=0).tolist(),max=a.max(axis=0).tolist())
    doc['accessors'].append(spec)
    return len(doc['accessors'])-1
names='Pelvis Lumbar Chest Neck Head ClavicleA ClavicleB BicepA BicepB ForeA ForeB HandA HandB ThighA ThighB ShinA ShinB ShoeA ShoeB ToeA ToeB'.split()
nodes=doc['nodes']
nodes.append(dict(name='Field',rotation=[-2**-.5,0,0,2**-.5],children=[1,22,23]))
bind=np.array(athlete['bind'])
inv=np.tile(np.eye(4),(21,1,1))
inv[:,3,:3]=-bind
doc['skins']=[dict(joints=list(range(1,22)),skeleton=1,inverseBindMatrices=acc(inv,'MAT4'))]
for j,name in enumerate(names):
    parent=PARENTS[j]
    node=dict(name=name,translation=(bind[j]-(bind[parent] if j else 0)).tolist())
    children=[k+1 for k,p in enumerate(PARENTS[:21]) if p==j]
    if children:node['children']=children
    nodes.append(node)
nodes.extend([dict(name='Receiver',mesh=0,skin=0),dict(name='Football',mesh=1)])
v=np.frombuffer(base64.b64decode(athlete['verts']),dtype=[('p','<i2',3),('j','u1',4),('w','u1',4),('c','u1')])
ix=np.frombuffer(base64.b64decode(athlete['index']),dtype='<u4')
palette=[0x0b9472,0xf5b325,0xf5b325,0xe7f0f3,0x16202b,0x18232b,0xd7dfe6,0x15252e,0x0b916b,0x1d2a3f,0xa4674d,0xe9eae3,0x313743,0xb5b9c0,0x15212a]
colors=np.array([[(c>>i)&255 for i in [16,8,0]] for c in palette])/255
colors=np.where(colors<.04045,colors/12.92,((colors+.055)/1.055)**2.4)
assert np.all(np.sum(v['w'],axis=1)==255)
doc['materials']=[dict(doubleSided=True,pbrMetallicRoughness=dict(metallicFactor=0,roughnessFactor=.67)),
                  dict(pbrMetallicRoughness=dict(metallicFactor=0,roughnessFactor=.85,baseColorFactor=[.55,.13,.03,1]))]
def mesh(name,pos,indices,extra,material):
    tris=np.asarray(indices).reshape(-1,3)
    a,b,c=pos[tris].transpose(1,0,2)
    normals=np.zeros_like(pos)
    for col in tris.T: np.add.at(normals,col,np.cross(b-a,c-a))
    lengths=np.linalg.norm(normals,axis=1)
    normals[lengths<1e-12]=[0,0,1]
    normals/=np.linalg.norm(normals,axis=1)[:,None]
    attrs=dict(POSITION=acc(pos,'VEC3',bounds=True),NORMAL=acc(normals,'VEC3'),**extra)
    doc['meshes'].append(dict(name=name,primitives=[dict(attributes=attrs,indices=acc(tris.ravel(),'SCALAR','<u4'),material=material)]))
mesh('Field athlete',v['p']/1000,ix,dict(COLOR_0=acc(colors[v['c']],'VEC3'),JOINTS_0=acc(v['j'],'VEC4','u1'),WEIGHTS_0=acc(v['w'],'VEC4','u1',normalized=True)),0)
# A ball proxy is included to keep the hand timing visible.
u,h=np.meshgrid(np.arange(24)*np.pi/12,np.arange(13)*np.pi/12)
xyz=np.stack([.14*np.cos(h),.09*np.sin(h)*np.cos(u),.09*np.sin(h)*np.sin(u)],axis=2).reshape(-1,3)
faces=[]
for y in range(12):
    for x in range(24):
        a=y*24+x;b=y*24+(x+1)%24
        if y!=11:faces.append([a,a+24,b+24])
        if y!=0:faces.append([a,b+24,b])
mesh('Ball',xyz,faces,{},1)
clock=acc(np.arange(82)/60,'SCALAR',bounds=True)
def channel(j,path,values):
    if path=='rotation':
        values=values.copy()
        flips=np.sum(values[1:]*values[:-1],axis=1)<0
        values[1:]*=np.cumprod(np.where(flips,-1,1))[:,None]
    channels.append(dict(sampler=len(samplers),target=dict(node=j,path=path)))
    samplers.append(dict(input=clock,output=acc(values,'VEC4' if path=='rotation' else 'VEC3')))
for i,encoded in enumerate(bank):
    data=np.frombuffer(base64.b64decode(encoded),dtype='<i2').reshape(82,163)
    pos=data[:,:63].reshape(-1,21,3)/1000
    rot=Rotation.from_quat(data[:,75:159].reshape(-1,4)).as_matrix().reshape(-1,21,3,3)
    channels=[];samplers=[]
    label='_'.join([f'{i+1:03d}',('Aggressive','Possession','RAC')[i//120],
                  ('Ahead','FrontR','Right','BackR','Behind','BackL','Left','FrontL')[i//15%8],
                  ('Scoop','Waist','Chest','Face','High')[i//3%5],('Gather','Lead','Pivot')[i%3]])
    for j,parent in enumerate(PARENTS[:21]):
        # The recorder supplies world rotations relative to bind. Convert
        # back to local transforms so a DCC can edit the parent chains.
        basis=rot[:,parent].transpose(0,2,1) if j else np.eye(3)
        delta=pos[:,j]-(pos[:,parent] if j else 0)
        channel(j+1,'translation',(basis@delta[...,None]).squeeze(-1))
        channel(j+1,'rotation',Rotation.from_matrix(basis@rot[:,j]).as_quat())
    ball=data[:,159:162]/1000
    channel(23,'translation',ball)
    tangent=np.gradient(ball,axis=0)
    tangent[37:]=rot[37:,2,:,0]
    az=np.arctan2(tangent[:,1],tangent[:,0])
    el=-np.arctan2(tangent[:,2],np.linalg.norm(tangent[:,:2],axis=1))
    channel(23,'rotation',Rotation.from_euler('ZY',np.stack([az,el],axis=1)).as_quat())
    doc['animations'].append(dict(name=label,channels=channels,samplers=samplers,extras=dict(contactSeconds=37/60)))
align()
doc['buffers']=[dict(byteLength=len(blob))]
js=json.dumps(doc,separators=(',',':')).encode()
js+=b' '*(-len(js)%4)
with (docs/'ReceiverLibrary.glb').open('wb') as out:
    out.write(struct.pack('<4sIII4s',b'glTF',2,28+len(js)+len(blob),len(js),b'JSON'))
    out.write(js)
    out.write(struct.pack('<I4s',len(blob),b'BIN\x00'))
    out.write(blob)
print(len(doc['animations']),'named GLB animations')
