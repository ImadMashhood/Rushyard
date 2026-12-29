"""Measure FISUTV 100 metres hurdles at 25 fps, using the original source indices."""
from pathlib import Path
import cv2
import numpy as np
import sys
import torch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tackle'))
from extract import solve
source,out,gem=map(Path,sys.argv[1:])
# Crop about the second visible lane. Coordinates measured at 320x180.
guide=np.array([(219,78,89),(225,77,90),(230,77,87),(235,77,88),(240,78,83),
    (245,78,85),(250,79,86),(255,77,84),(260,78,85),(265,76,78),(270,67,80),
    (275,62,81),(280,61,81),(285,60,79),(290,57,76),(295,54,75),(300,52,79),(305,50,77)])
torch.set_num_threads(3)
cap=cv2.VideoCapture(str(source))
assert abs(cap.get(5)-25)<.01 and int(cap.get(3))==1920
frames=[]
for i in range(306):
    ok,im=cap.read()
    if i>=219:
        # No time interpolation. Crop at native resolution for foot detail.
        frames.append(cv2.cvtColor(im[190:766,:1024],cv2.COLOR_BGR2RGB))
ids=np.arange(219,306)
boxes=np.stack([6*np.interp(ids,guide[:,0],guide[:,1]),6*np.interp(ids,guide[:,0],guide[:,2])-190,np.full(len(ids),355)],1)
out.mkdir(exist_ok=True,parents=True)
solve({'race':(frames,boxes[:,None].astype('f'),ids)},out,gem,{'race':266},fps=25)
