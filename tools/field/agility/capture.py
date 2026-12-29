"""GEM-X, 30 Hz. Keyed crop centres and size at 320x180, original source frame numbers."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tackle'))
import cv2
import numpy as np
import torch
from extract import solve

takes={
'right':('film/rb',8668,[(8657,149,84,91),(8663,149,84,92),(8669,145,85,86),(8675,144,89,85),(8681,169,82,82),(8687,190,81,82)]),
'left':('film/rb',47584,[(47562,80,67,90),(47576,80,67,90),(47583,76,69,82),(47590,91,73,81),(47597,104,71,80)]),
'brake':('film/rb',32862,[(32840,212,64,93),(32847,205,62,93),(32854,218,64,90),(32861,219,69,85),(32868,186,63,88),(32875,176,58,86)]),
'plant':('film/rb',33096,[(33078,165,76,88),(33090,161,81,82),(33096,154,83,76),(33102,156,82,83),(33108,164,76,88)]),
'retreat':('film/qb',55937,[(55922,247,81,99),(55930,224,79,94),(55938,206,77,89),(55946,185,74,84),(55954,145,77,88)]),
'layout':('football/629070',4224,[(4215,144,85,129),(4219,154,84,119),(4223,172,82,128),(4227,170,76,139),(4231,186,89,145),(4235,208,105,138),(4239,173,119,131)]),
'low':('football/629070',3974,[(3967,188,73,139),(3973,247,91,150),(3978,195,114,163),(3981,137,120,168),(3984,65,127,166)])}
def read(root,name,rows):
    cap=cv2.VideoCapture(str(root/(name+'.mp4')),cv2.CAP_FFMPEG,[cv2.CAP_PROP_N_THREADS,3])
    assert abs(cap.get(5)-30)<.1 and abs(cap.get(3)/cap.get(4)-16/9)<.001
    ids=np.arange(rows[0][0],rows[-1][0]+1)
    cap.set(1,int(ids[0]))
    frames=[cv2.cvtColor(cv2.resize(cap.read()[1],(1024,576)),cv2.COLOR_BGR2RGB) for _ in ids]
    cap.release()
    r=np.array(rows)
    boxes=np.stack([np.interp(ids,r[:,0],p) for p in r.T[1:]],1)
    return frames,(boxes[:,None]*3.2).astype('f'),ids
if __name__=='__main__':
    torch.set_num_threads(3)
    root,out,gem=map(Path,sys.argv[1:])
    out.mkdir(exist_ok=True,parents=True)
    solve({k:read(root,f,rows) for k,(f,_,rows) in takes.items()},out,gem,{k:t[1] for k,t in takes.items()})
