"""Compare native GEM-X projected trajectories with the existing HALPE26 tracker.
Run with ~/.cache/rushyard-athlete/tackle/v/bin/python after review_capture.
Store all working files in cache. Recreate only joint-angle data for fictional bodies.
"""
from pathlib import Path
import csv, sys, json
import cv2
import numpy as np
from scipy.ndimage import gaussian_filter1d
from scipy.optimize import linear_sum_assignment

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'motion'))
import track, track_feet
cache=Path.home()/'.cache/rushyard-athlete'
src=cache/'review_capture'
out=cache/'review_skeleton'
out.mkdir(exist_ok=True, parents=True)
ids=np.arange(138,196)
# Framing in a 640x360 reference. Last coordinate rotates the moving
# crop upright to help the model through a nearly horizontal leap.
roi=np.array([
[138,225,225,232,12],[142,262,225,232,9],[146,290,225,235,11],
[150,321,225,238,5],[154,353,225,249,-8],[158,373,202,265,-21],
[162,405,175,235,-30],[165,414,157,222,-34],[167,426,151,203,-45],
[171,420,153,213,-59],[176,406,177,246,-75],[181,409,196,243,-83],
[185,388,239,223,-65],[189,377,262,215,-62],[195,386,284,201,-50]])
# Reference labels placed on the source before seeing either reconstruction.
# Paired landmarks on adjacent limbs often overlap in a side view. A one-
# point label compares against the closer limb of that type. No left/right
# score is asserted. Every label is scored, even at low confidence.
marks={
138:dict(shoulder=[[226,158],[258,162]],wrist=[[156,192],[300,180]],hip=[[221,228]],knee=[[227,275],[249,273]],ankle=[[171,289],[224,325]]),
146:dict(shoulder=[[291,163]],elbow=[[300,194]],wrist=[[341,211]],hip=[[275,231]],knee=[[268,291],[329,258]],ankle=[[225,322],[352,317]]),
154:dict(shoulder=[[329,141]],elbow=[[360,123]],wrist=[[386,110]],hip=[[343,226]],knee=[[371,271],[390,251]],ankle=[[373,334]]),
158:dict(shoulder=[[338,129]],elbow=[[380,111]],wrist=[[406,93]],hip=[[368,199]],knee=[[379,251],[418,195]],ankle=[[378,315],[445,250]]),
162:dict(shoulder=[[365,115]],elbow=[[404,115]],wrist=[[435,112]],hip=[[379,185]],knee=[[411,220],[419,158]],ankle=[[404,269],[468,185]]),
165:dict(shoulder=[[375,115]],elbow=[[413,116]],wrist=[[444,114]],hip=[[392,183]],knee=[[425,154]],ankle=[[474,158]]),
167:dict(shoulder=[[384,114]],elbow=[[412,119]],wrist=[[438,113]],hip=[[401,180]],knee=[[431,154]],ankle=[[479,157]]),
171:dict(shoulder=[[370,129]],elbow=[[401,129]],hip=[[415,173]],knee=[[450,150]],ankle=[[488,157],[473,188]]),
176:dict(shoulder=[[353,173]],elbow=[[370,211]],wrist=[[350,237]],hip=[[413,175]],knee=[[461,154]],ankle=[[505,166],[482,185]]),
181:dict(shoulder=[[367,191]],elbow=[[403,229]],wrist=[[392,247],[320,218]],hip=[[404,195]],knee=[[445,171]],ankle=[[489,191]]),
185:dict(shoulder=[[341,225],[393,237]],elbow=[[316,246],[409,268]],wrist=[[316,285],[424,299]],hip=[[392,210]],knee=[[409,186]]),
189:dict(shoulder=[[345,265],[392,278]],elbow=[[331,304],[409,324]],wrist=[[341,346]],hip=[[373,234]],knee=[[367,212]])
}
groups=['shoulder','elbow','wrist','hip','knee','ankle']
# body joint correspondences, last two are toe and heel (GEM has no heel).
rtm_ids=[[5,6],[7,8],[9,10],[11,12],[13,14],[15,16],[20,21],[24,25]]
gem_ids=[[12,40],[13,41],[14,42],[67,72],[68,73],[69,74],[71,76],[69,74]]
def frames():
    c=cv2.VideoCapture(str(src/'dropkick.webm'))
    assert abs(c.get(5)-50)<.01
    for i in range(ids[-1]+1):
        ok,im=c.read()
        assert ok
        if i>=ids[0]:yield cv2.resize(im,(640,360))
    c.release()
def track26():
    net=track.session('feet',Path.home()/'.cache/rushyard-motion',2)
    k=[]
    for f,im in zip(ids,frames()):
        x,y,s,a=[np.interp(f,roi[:,0],v) for v in roi.T[1:]]
        mat=cv2.getRotationMatrix2D((x,y),a,1)
        crop=cv2.warpAffine(im,mat,(640,360))
        joint=track.pose(net,crop,np.array([x-.37*s,y-.46*s,x+.37*s,y+.46*s]))
        joint[:,:2]=cv2.transform(joint[None,:,:2],cv2.invertAffineTransform(mat))[0]
        k.append(joint)
    np.save(out/'halpe.npy',k)
    return np.array(k)
def project():
    b=np.load(src/'dropkick.npz')
    assert np.array_equal(b['ids'],ids)
    xyz=b['xyz'][0]
    q=xyz@b['K'].T
    pix=q[:,:,:2]/q[:,:,2:]*.625
    return pix
def compare(pred):
    result={}
    for name,j in pred.items():
        errs=[]
        detail=[]
        for frame,v in marks.items():
            for key,pts in v.items():
                z=j[frame-138,groups.index(key)]
                d=np.linalg.norm(z[None]-np.array(pts)[:,None],axis=-1)
                r,c=linear_sum_assignment(d)
                for a,b in zip(r,c):
                    errs.append(d[a,b])
                    detail.append((frame,key,a,pts[a][0],pts[a][1],*z[b],d[a,b]))
        with open(out/(name+'_residuals.csv'),'w') as f:
            w=csv.writer(f);w.writerow(('frame','joint','observation','x','y','pred_x','pred_y','error_px'));w.writerows(detail)
        result[name]={}
        for group,after in [('approach',False),('recoil',True),('all',None)]:
            e=np.array([row[-1] for row in detail if after is None or (row[0]>167)==after])
            result[name][group]=dict(labels=len(e),mean_px=float(e.mean()),median_px=float(np.median(e)),within_20px=float((e<=20).mean()))
    (out/'metrics.json').write_text(json.dumps(result,indent=2)+'\n')
    print(result)
def clean(j,name):
    q=j.copy()
    # Identity swap between the strides and brief double-detections of
    # one foot. Keep the crossing corrections out of the raw accuracy test.
    flip,blanks=([(151,157)],[151,157,159]) if name=='RTM' else ([(149,155)],[148,151,154])
    for a,b in flip:
        q[a-138:b-138,3:]=q[a-138:b-138,3:,::-1]
    for frame in blanks:
        t=frame-138
        q[t,3:]=.5*(q[t-1,3:]+q[t+1,3:])
    # The far arm is hidden behind the torso for this portion.
    if name=='RTM':
        for i in range(151,162):
            u=(i-150)/12
            q[i-138,1:3,0]=(1-u)*q[12,1:3,0]+u*q[24,1:3,0]
        q[20,6:,1]=.5*(q[18,6:,1]+q[22,6:,1])
    return gaussian_filter1d(q,.85,axis=0,mode='nearest')
def angle(v):
    return np.degrees(np.arctan2(v[...,0],v[...,1]))
def flex(a,b):
    return np.abs((angle(a)-angle(b)+180)%360-180)
def export(name,j):
    q=clean(j,name)
    shoulder,elbow,hand,hips,knee,ankle,toe,heel=np.moveaxis(q,1,0)
    hip=np.mean(hips,axis=1)
    scale=186/220 # estimate in frame 138, not measured stature
    dx=(hip[:,0]-hip[0,0])*scale
    dz=(hip[0,1]-hip[:,1])*scale
    pitch=angle(hip-shoulder.mean(1))
    thigh=angle(knee-hips)
    bend=-flex(knee-hips,ankle-knee)
    arm=(angle(elbow-shoulder)-pitch[:,None]+180)%360-180
    curl=flex(elbow-shoulder,hand-elbow)
    foot=angle(toe-heel)-90
    # Projected foot length becomes unreliable as boots rotate edge-on.
    # Use the shin direction as a conservative anatomical limit.
    foot=thigh+bend+np.clip((foot-thigh-bend+180)%360-180,-34,29)
    motion=np.column_stack([dx,dz,pitch,thigh[:,0],bend[:,0],thigh[:,1],bend[:,1],arm[:,0],curl[:,0],arm[:,1],curl[:,1],foot])
    # During the post-contact tumble, a projected axis crosses +/-180.
    # Filter continuous angles to avoid an artificial full turn.
    motion[:,2:] = np.unwrap(motion[:,2:], axis=0, period=360.)
    motion=gaussian_filter1d(motion,.76,axis=0,mode='nearest')
    motion[:,:2]-=motion[0,:2].copy()
    rows=np.column_stack([ids,motion])
    np.savetxt(out/('Kick'+name+'.csv'),rows,fmt='%.3f',delimiter=',',header=columns,comments='')
    return 'inline constexpr float Kick'+name+'[58][14]={\n'+''.join('    {'+', '.join(f'{v:.2f}f' for v in row)+'},\n' for row in rows)+'};\n'
columns='Frame,TravelCm,HipRiseCm,Pitch,ThighL,ShinL,ThighR,ShinR,ArmL,ElbowL,ArmR,ElbowR,ToeL,ToeR'
if __name__=='__main__':
    x=track26()
    gem=project()
    pred={'RTM': x[:,rtm_ids,:2], 'GEM':gem[:,gem_ids]}
    compare(pred)
    lines=['#pragma once','// Generated by tools/review_skeleton/dropkick.py. See README.md for attribution.',
           '// Side projection, 50 Hz. Coordinates and signs follow PlayerMotion.',
           '// '+columns]+[export(n,q) for n,q in pred.items()]
    Path(__file__).with_name('KickCandidates.h').write_text('\n'.join(lines)+'\n')
