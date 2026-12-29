"""Capture named, short football movements from silent DVIDS sources with GEM-X.

Run with PYTHONPATH pointing at the installed GEM-X checkout, passing the
folder of silent videos, a fresh cache folder and that GEM-X checkout path.
The player crops are manually keyed on 240x135 scouting frames. Keep all
original frame IDs. Write final compressed native-77 fits alongside optional
feature caches, outside the repository until reviewed.
"""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

# ID followed by measured square crop centers and size. A crop can extend
# beyond a frame for a partial body. Confidence is preserved by the estimator.
TAKES = {
    'flag':(629070,[(4668,130,80,161),(4676,130,84,165),(4684,120,95,164),(4690,115,106,166),(4698,111,99,168),(4706,116,94,169)]),
    'offering':(629070,[(3544,150,78,154),(3551,144,84,152),(3559,139,89,151),(3568,138,94,154),(3577,128,94,154),(3584,131,90,156),(3596,129,86,156)]),
    'stride':(629070,[(4285,128,69,115),(4292,130,65,126),(4300,131,71,126),(4310,118,78,130),(4318,123,87,135),(4325,128,93,149),(4332,138,90,151)]),
    'knock':(629070,[(5196,119,75,152),(5210,103,82,151),(5219,92,90,144),(5227,90,90,145),(5235,93,90,150),(5246,95,88,148),(5253,92,88,148)]),
    'overrun':(947001,[(5372,89,58,119),(5380,91,61,132),(5394,84,74,134),(5408,95,75,125),(5422,96,77,119),(5436,103,81,126),(5450,85,77,128),(5464,82,77,130),(5478,75,77,134),(5486,72,77,138)]),
    'shed':(947001,[(5495,88,85,149),(5506,96,77,147),(5520,88,84,151),(5534,112,75,163),(5548,119,74,168),(5562,103,77,177),(5576,85,74,178),(5589,95,73,183),(5604,79,64,170)]),
    'peel':(947001,[(8074,177,88,148),(8080,169,88,145),(8096,165,85,145),(8112,173,88,145),(8128,176,89,139),(8144,169,85,144),(8160,175,81,149),(8176,181,83,148),(8192,189,83,147)]),
    'arms':(947001,[(9292,95,75,118),(9300,91,75,124),(9320,78,65,118),(9340,80,73,120),(9360,91,80,133),(9380,95,78,138),(9400,102,80,151),(9410,100,84,156)]),
    'roar':(990457,[(1554,168,89,87),(1562,162,87,88),(1574,157,86,89),(1586,151,87,89),(1598,150,87,96),(1610,153,88,102),(1622,144,86,110),(1634,141,88,117),(1646,141,88,118),(1658,139,85,127),(1670,143,86,132)]),
    'join':(990457,[(12105,80,72,171),(12110,85,72,164),(12120,82,79,154),(12130,89,83,142),(12140,91,83,134),(12150,68,85,124),(12160,56,87,124),(12170,77,87,116)]),
    'echo':(990457,[(1554,101,88,82),(1562,91,87,87),(1574,92,85,92),(1586,88,85,98),(1598,89,88,104),(1610,94,88,110),(1622,94,92,115),(1634,95,87,123),(1646,103,82,124),(1658,104,80,132),(1670,101,84,128)]),
    'reset':(990457,[(6468,160,80,141),(6485,156,78,145),(6500,151,81,148),(6536,154,81,153),(6554,142,78,156),(6570,142,78,152),(6585,148,78,153)]),

# Losing / reset steps
    'trudge':(947542,[(14205,61,85,115),(14225,46,80,108),(14245,28,76,104),(14265,24,80,98),(14285,24,74,89),(14305,28,71,82),(14325,26,70,75),(14345,31,63,70)]),
    'walkoff':(947542,[(14205,168,77,99),(14225,146,75,96),(14245,129,72,94),(14265,113,70,92),(14285,114,67,81),(14305,110,65,77),(14325,109,64,76),(14345,109,64,73),(14365,106,64,70),(14385,99,63,71)]),
    'dejected':(947542,[(14485,81,65,107),(14505,86,65,105),(14525,99,65,105),(14545,105,61,108),(14565,127,61,107),(14585,130,63,110),(14605,140,63,110)]),
    'standby':(947000,[(4240,134,70,133),(4260,113,74,142),(4280,118,74,145),(4300,100,70,145),(4320,108,70,145),(4340,116,68,142),(4360,129,70,145),(4380,150,70,144)]),
    'beatdeep':(947000,[(5360,99,81,122),(5380,134,82,124),(5400,157,83,125),(5420,168,80,125),(5440,173,78,125),(5460,156,81,126),(5480,148,76,124),(5500,137,76,124),(5520,121,78,126),(5540,103,77,135),(5560,87,76,137)]),
# Positive / active
    'claim':(947000,[(5600,157,64,144),(5620,161,63,149),(5640,112,62,151),(5660,34,66,150)]),
    'jumpup':(947000,[(14680,128,83,126),(14705,128,85,125),(14730,135,83,120),(14755,133,80,125),(14780,129,79,128),(14805,136,79,128),(14830,126,77,132),(14855,119,79,133)]),

# no. 8 arms out high then settling into group
    'raise8':(947000,[(7852,36,78,94),(7876,44,74,100),(7900,27,68,102),(7924,36,69,104),(7948,36,70,104),(7972,35,72,106),(7996,46,80,109)]),
# no. 26 arms out to teammate, double step at sideline
    'taps26':(947000,[(8092,159,92,113),(8116,94,80,124),(8140,71,76,123),(8164,78,76,121),(8188,68,76,119),(8212,57,78,118)]),
# celebrate stepping over a dropped ball
    'step16':(947000,[(5640,202,64,151),(5660,162,67,150),(5680,99,66,146),(5700,112,68,147),(5720,99,78,142),(5740,113,79,142),(5760,110,79,146),(5780,139,79,148)]),
}
def main(source, out, gem, names):
    import cv2 as cv
    import numpy as np
    sys.path.insert(0,str(ROOT/'tools/field/tackle'))
    from extract import solve,torch
    torch.set_num_threads(2)
    cv.setNumThreads(1)
    out.mkdir(exist_ok=True,parents=True)
    groups={}
    for key in names or TAKES:
        video, path = TAKES[key]
        if (out/(key+'.npz')).exists():
            continue
        cap=cv.VideoCapture(str(source/f'{video}.mp4'),cv.CAP_FFMPEG,[cv.CAP_PROP_N_THREADS,2])
        hz=cap.get(cv.CAP_PROP_FPS)
        # Keep each single-source clip within the 120-frame temporal limit.
        low, high=path[0][0],path[-1][0]
        if high-low>118:
            mid=(low+high)//2
            low, high=mid-59,mid+59
        ids=np.arange(low,high+1)
        cap.set(cv.CAP_PROP_POS_FRAMES,int(ids[0]))
        frames=[]
        for i in ids:
            ok, frame=cap.read()
            assert ok and int(cap.get(cv.CAP_PROP_POS_FRAMES))==i+1
            frames.append(cv.cvtColor(cv.resize(frame,(1024,576),interpolation=cv.INTER_AREA),cv.COLOR_BGR2RGB))
        cap.release()
        x=np.array(path)
        b=np.stack([np.interp(ids,x[:,0],v) for v in x.T[1:]],axis=1)
        groups.setdefault(hz,{})[key]=(frames,(b[:,None,:]*1024/240).astype('f'),ids)
        print(key, video, hz, len(frames),flush=True)
    import fcntl
    guard=(out/'gpu.lock').open('w')
    fcntl.flock(guard.fileno(),fcntl.LOCK_EX)
    for hz,g in groups.items():
        solve(g,out,gem,{k:0 for k in g},fps=hz)

if __name__=='__main__':
    main(*map(Path,sys.argv[1:4]),sys.argv[4:])
