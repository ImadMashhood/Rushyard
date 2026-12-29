"""Reprocess ROIs from track.py with HALPE26. Includes heels and both toe landmarks."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import json, csv, argparse, cv2
import numpy as np
import track

LANDMARKS = track.JOINTS + ['head','neck','pelvis','left_big_toe','right_big_toe',
                             'left_small_toe','right_small_toe','left_heel','right_heel']
track.MODELS['feet'] = ('rtmpose-m_simcc-body7_pt-body7-halpe26_700e-256x192-4d3e73dd_20230605.zip',
                        '55b81170e236040b59fc792ad0a8315301ac4c079a3bdb1095d838aad3088d18')

def refine(src):
    meta=json.loads((src/'meta.json').read_text())
    out=args.output/src.name
    out.mkdir(parents=True,exist_ok=True)
    if (out/'meta.json').exists() and not args.force:
        return
    cap=cv2.VideoCapture(str(args.film/meta['source']),cv2.CAP_FFMPEG,[cv2.CAP_PROP_N_THREADS,1])
    if not cap.isOpened(): raise IOError(meta['source'])
    cap.set(cv2.CAP_PROP_POS_FRAMES,meta['start'])
    hits=np.zeros(26,int)
    with (src/'boxes.csv').open() as f, (out/'joints.csv').open('w',newline='') as g:
        writer=csv.writer(g)
        writer.writerow(['frame','time_s','joint','x','y','confidence'])
        count=0
        for idx,row in enumerate(csv.DictReader(f),meta['start']):
            if int(row['frame'])!=idx: raise ValueError(idx)
            ok,img=cap.read()
            if not ok: raise IOError(idx)
            t=cap.get(cv2.CAP_PROP_POS_MSEC)*.001 or idx/meta['fps']
            box=[row[k] for k in ('x1','y1','x2','y2')]
            j=track.pose(model,img,np.array(box,float)) if all(box) else np.zeros((26,3))
            hits+=j[:,2]>=meta['threshold']
            count+=1
            for label,(x,y,c) in zip(LANDMARKS,j):
                writer.writerow((idx,round(t,7),label,round(x,3) if c else '',round(y,3) if c else '',round(c,5)))
    cap.release()
    if count!=meta['frames']: raise ValueError(src)
    meta.update(above_threshold=dict(zip(LANDMARKS,hits.tolist())),models={'feet':track.MODELS['feet']},
                layout='Halpe26 with hip center named pelvis')
    (out/'meta.json').write_text(json.dumps(meta,indent=2)+'\n')
    print(src.name,count,round(hits[20:].mean()/count,3),flush=True)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('film','tracks','output'): p.add_argument(name,type=Path)
    p.add_argument('--workers',type=int,default=4)
    p.add_argument('--force',action='store_true')
    args=p.parse_args()
    cv2.setNumThreads(1)
    model=track.session('feet',Path.home()/'.cache/rushyard-motion',1)
    with ThreadPoolExecutor(args.workers) as pool:
        list(pool.map(refine,sorted(f.parent for f in args.tracks.glob('*/meta.json'))))
