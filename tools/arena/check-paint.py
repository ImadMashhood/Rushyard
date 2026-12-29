"""Measure painted vs digital line survival in -FieldReview game captures."""
from pathlib import Path
import argparse
import subprocess
import numpy as np

def pixels(path):
    data=subprocess.check_output(['ffmpeg','-v','error','-i',str(path),'-frames:v','1',
                                 '-pix_fmt','rgb24','-f','rawvideo','-'])
    return np.frombuffer(data,dtype=np.uint8).reshape(-1,3).astype(np.int16)

def white(rgb):
    return (rgb.min(axis=1)>155) & (np.ptp(rgb,axis=1)<42)

def guide(rgb):
    red,green,blue=rgb.T
    return (red>172) & (green>142) & (blue<158) & (green>blue+58)

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('captures',type=Path)
    folder=ap.parse_args().captures
    fresh,once,churned=[pixels(folder/f'FieldReview0{j}.png') for j in (5,6,7)]
    paint=white(fresh)
    digital=guide(fresh)
    assert paint.sum()>1000 and digital.sum()>1000,'Camera or test guides missing'
    loss=[]
    for tag,frame in [('One slide',once), ('Eight slides',churned)]:
        gone=1-white(frame[paint]).mean()
        survival=guide(frame[digital]).mean()
        print(f'{tag} · original white pixels obscured {gone:.2%}, yellow pixels retained {survival:.2%}')
        assert survival>.975,'The first down guide is covered'
        loss.append(gone)
    assert .005<loss[0]<loss[1]-.04 and loss[1]<.8,'Check abrasion and paint registration'

if __name__=='__main__':
    main()
