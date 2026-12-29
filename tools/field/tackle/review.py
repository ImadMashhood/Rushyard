"""Local QA only. Compare detections and projected 3D to actual frame pixels."""
from pathlib import Path
import sys,cv2 as c,numpy as np
EDGES=[(0,3),(3,6),(3,40),(3,12),(40,41),(41,42),(12,13),(13,14),
       (0,67),(67,68),(68,69),(69,70),(0,72),(72,73),(73,74),(74,75)]
def review(source,folder,out):
    v=c.VideoCapture(str(source))
    rows=[]
    for name,first in [('sideline',3496),('pocket',3018),('chase',5467),('rear',2386),('high',5312)]:
        xy=np.array([np.load(folder/f'{name}-{r}-kp.npy') for r in (0,1)])
        p=folder/(name+'.npz')
        if p.is_file():
            z=np.load(p)
            s=z['xyz']@z['K'].T
            proj=s[...,:2]/s[...,2:]
        sample=np.linspace(0,xy.shape[1]-1,6).astype(int)
        v.set(1,first)
        row=[]
        for j in range(xy.shape[1]):
            ok,pic=v.read()
            if j not in sample:continue
            centers=xy[:,j,0,:2].mean(0)
            a,b=np.clip(centers.astype(int)-[265,255],[0,0],[494,66])
            for r,col in enumerate([(0,231,255),(255,255,0)]):
                for u,l in EDGES:
                    def pt(q,i):return tuple(np.rint(q[r,j,i,:2]).astype(int))
                    if p.is_file():c.line(pic,pt(proj,u),pt(proj,l),col,3,c.LINE_AA)
                    elif min(xy[r,j,u,2],xy[r,j,l,2])>.35:c.line(pic,pt(xy,u),pt(xy,l),col,3,c.LINE_AA)
                    if xy[r,j,l,2]>.4:c.circle(pic,pt(xy,l),5,col,-1)
            pic=c.resize(pic[b:b+510,a:a+530],(212,204))
            c.putText(pic,str(first+j),(3,18),0,.5,(255,255,255),1,c.LINE_AA)
            row.append(pic)
        rows.append(np.hstack(row))
    c.imwrite(str(out),np.vstack(rows))
if __name__=='__main__':review(*map(Path,sys.argv[1:]))
