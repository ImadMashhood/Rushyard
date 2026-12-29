"""Clean and fit the local single-view reconstruction to the actual SOMA T-pose."""
import trimesh, numpy as np
from pathlib import Path
from PIL import Image, ImageFont, ImageDraw
from scipy.ndimage import distance_transform_edt
root=Path(__file__).resolve().parents[2]
out=root/'art/Field'
m=trimesh.load(out/'Source.ply')
m=max(m.split(only_watertight=False,repair=False),key=lambda o:len(o.vertices))
m=m.simplify_quadric_decimation(face_count=55000)
m.fix_normals()
# A right handed turn from image right/up/front to the simulation axes.
r,h,d=m.vertices.T
r=r+.003
a=np.abs(r)
sg=np.sign(r)
blend=lambda t:np.clip(t,0,1)**2*(3-2*np.clip(t,0,1))
arm=blend((a-.17)/.14)*blend((h-.325)/.15)
leg=blend((.10-h)/.46)
foot=blend((-.82-h)/.13)
cx=np.interp(h,[-1,-.8,-.53,-.32,-.04,.12,.4,.61,.69,.99],[.054,.057,.062,.035,.033,.02,.011,.018,.04,.04])
x=d*.91+cx+arm*np.interp(a,[.18,.35,.55,.71,.83,1],[.01,.03,.016,-.016,-.053,-.094])
y=sg*(a*.91-leg*np.interp(h,[-1,-.87,-.5,-.28,.1],[.089,.089,.074,.047,.011])*blend(a/.108))
z=np.interp(h,[-1,-.88,-.45,.08,.2,.56,.69,.99],[0,.104,.49,1,1.111,1.43,1.56,1.834])
z+=arm*(.56-np.interp(a,[.17,.33,.46,.74,1],[.56,.552,.542,.55,.545]))*.76
xyz=np.c_[x,y,z]
# Folded surfaces are mapped by anatomical region to avoid sampling the void between arms and torso.
alpha=np.array(Image.open(out/'Tpose.png').getchannel('A'))
inside=alpha>220
dist,ind=distance_transform_edt(distance_transform_edt(inside)<6,return_indices=True)
tx=r*.99
th=h+arm*(.010+(.55-h)*.18)
th=np.where(h<-.2,h*.99,th)
# A back panel has a raised neckline, rather than a second opening.
th-=.14*blend((h-.40)/.19)*(1-blend((a-.105)/.102))*blend((-d-.04)/.045)
# Keep the high-contrast pant edge away from the texture silhouette.
pants=blend((.16-h)/.045)*blend((h+.46)/.065)
line=np.interp(h,[-.46,-.32,-.18,0,.15],[.197,.171,.139,.123,.095])
tx=tx*(1-pants)+sg*(line+(a-line)*.65)*pants
ty,tx=np.clip(np.rint(np.array([(1-th)*.5,(tx+1)*.5])*1253).astype(int),0,1253)
i,j=ind[:,ty,tx]
uv=np.c_[(j+.5)/1254,1-(i+.5)/1254]
# UV1 addresses the two rows of numbered jerseys. The second UV is confined to the torso.
uv2=np.c_[np.clip(.5+y*np.sign(x+.03)/.33,.003,.997),np.clip((z-1.19)/.30,.003,.997)]
# Front and back use opposite directions within a face. Keep the seams on the ribs.
q=m.faces
uaxis=y[q]*np.sign(x[q].mean(1)[:,None]+.02)
uv2=np.stack([np.clip(.50+uaxis/.32,.01,.99),np.clip((z[q]-1.175)/.326,.01,.99)],-1)
uv2[(np.abs(x[q].mean(1)+.02)<.057)|(h[q].mean(1)>.61)]=.01
cen=np.stack([a,h,d],1)[m.faces].mean(1)
w,b,f=cen.T
kind=np.zeros(len(w),dtype=np.int32)
kind[(b>.67)&(w<.163)&((f<.045)|(b>.853))]=1
kind[(b>.68)&(w<.016)&((f<.045)|(b>.853))]=2
kind[(b>.781)&(b<.852)&(f>.038)&(w<.132)]=3
kind[(b>.658)&(b<.67)&(w<.068)&(f<-.05)]=4
kind[(w>.305)&(w<.685)&(b>.36)&(b<.625)]=5
kind[(b<-.881)]=6
# Anatomical skin weights. A vertex's rest location is relative to the free pelvis.
wt=np.zeros((len(h),23))
def add(ix,v):wt[:,ix]+=v
def chain(influence,v,ids,pivots,radii):
    last=influence
    for ix,pt,rad in zip(ids,pivots,radii):
        nex=influence*blend((v-pt+rad)/(2*rad))
        add(ix,np.maximum(0,last-nex))
        last=nex
    add(ids[-1],last)
limb=blend((a-.17)/.153)*blend((h-.345)/.108)
lower=blend((1.08-z)/.26)
chain(1-lower-limb,z,[0,1,2,3,4,5,6],[1.025,1.10,1.184,1.458,1.514,1.57],[.05,.055,.055,.06,.045,.05])
for side,upper,hip in [(-1,7,15),(1,11,19)]:
    mask=(sg==side)
    chain(limb*mask,abs(y),[upper,upper+1,upper+2,upper+3],[.207,.453,.724],[.045,.064,.041])
    chain(lower*mask,-z,[hip,hip+1,hip+2],[-.485,-.085],[.082,.036])
    toe=wt[:,hip+2]*blend((x-.086)/.054)
    wt[:,hip+2]-=toe
    add(hip+3,toe)
wt/=wt.sum(1,keepdims=True)
np.savez(out/'fit.npz',xyz=xyz,tri=m.faces,uv=uv,uv2=uv2,kind=kind,wt=wt)
atlas=Image.new('RGB',(2048,1024))
draw=ImageDraw.Draw(atlas)
font=ImageFont.truetype(str(root/'Unreal/Rushyard/Content/Data/Anton.ttf'),149)
for i,num in enumerate([7,12,88,24,77,62,65,21,26,31,54,94,90,96]):
    tag=ImageFont.truetype(str(root/'Unreal/Rushyard/Content/Data/Barlow.ttf'),27)
    draw.text((i%8*256+128,i//8*256+27),'H O U S T O N' if i<7 else 'I N D Y',fill='white',anchor='mm',font=tag,stroke_width=1)
    draw.text((i%8*256+128,i//8*256+139),str(num),fill='white',anchor='mm',font=font,stroke_width=3)
atlas.save(out/'Digits.png')
print(m,len(wt),np.bincount(kind),xyz.min(0),xyz.max(0))
