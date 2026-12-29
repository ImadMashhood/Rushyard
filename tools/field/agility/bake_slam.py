"""Fit knee and elbow flexion from two aligned 10 Hz GEM-X tracks.

Input is the pivot.npz output from extract.solve, role 0 supporting, 1 lifted.
Discard the occluded ground frames. The UE motion supplies the final drive.
"""
import numpy as np
from pathlib import Path
import sys

def fit(data):
    values=[]
    for x,o in zip(data['xyz'],data['observed']):
        for pair in ((67,72),(12,40)):
            sides=[]
            confidence=[]
            for j in pair:
                u=x[:,j+1]-x[:,j]
                v=x[:,j+2]-x[:,j+1]
                cosine=(u*v).sum(1)/(np.linalg.norm(u,axis=1)*np.linalg.norm(v,axis=1))
                sides.append(np.degrees(np.arccos(np.clip(cosine,-1,1))))
                confidence.append(o[:,j:j+3,2].mean(1))
            weight=np.maximum(np.array(confidence)-.24,0)
            ids=np.arange(len(x))
            keep=(weight.sum(0)>.21)&(ids>=6)&(ids<=19)
            assert keep.sum()>=4
            angle=(weight*np.array(sides)).sum(0)/np.maximum(weight.sum(0),.001)
            curve=np.interp(np.arange(6,20),ids[keep],angle[keep])
            values.append(np.convolve(np.pad(curve,1,mode='edge'),[.15,.7,.15],'valid'))
    return np.array(values).T

if __name__=='__main__':
    curves=fit(np.load(sys.argv[1]))
    target=Path(__file__).resolve().parents[3]/'Unreal/Rushyard/Source/Rushyard/SlamData.h'
    lines=['#pragma once','// GEM-X reference, filtered by tools/field/agility/bake_slam.py.',
           '// Supporting knee, elbow and lifted knee, elbow. Six ticks per sample.',
           'inline constexpr float SlamFlex[][4]={']
    lines+=['    {%.1ff,%.1ff,%.1ff,%.1ff},'%tuple(c) for c in curves]
    target.write_text('\n'.join(lines+['};','']))
