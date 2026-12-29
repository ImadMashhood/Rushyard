"""Validate tracking coverage and package numbers without broadcast images or audio."""
import csv, json, argparse, zipfile, io
from pathlib import Path
from collections import Counter

def deliver(root, dest):
    counts=Counter()
    index=list(csv.DictReader((dest/'references.csv').open()))
    records=[]
    with zipfile.ZipFile(dest/'Tracking.zip','w',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
        for name in ['references.csv','events.csv','calibration.json','observations.csv','sprint.csv']:
            z.write(dest/name,name)
        for row in index:
            start,end=int(row['start']),int(row['end'])
            name=f"{Path(row['file']).stem}-{start:06d}"
            counts[row['action']]+=end-start+1
            for track,n in [('raw',17),('feet',26)]:
                d=root/track/name
                meta=json.loads((d/'meta.json').read_text())
                assert meta['source']==row['file'] and (start,end+1)==(meta['start'],meta['end']),name
                assert meta['frames']==end-start+1 and len(meta['above_threshold'])==n
                expected=list(meta['above_threshold'])
                for f in sorted(d.glob('*')):
                    if f.suffix in ('.csv','.json'): z.write(f,str(f.relative_to(root)))
                io_data=io.StringIO()
                out=csv.writer(io_data)
                out.writerow(['frame','time_s','side','heel_x','heel_y','heel_score','toe_x','toe_y','toe_score'])
                with (d/'joints.csv').open() as src:
                    data=csv.DictReader(src)
                    for fr in range(start,end+1):
                        group=[next(data) for _ in range(n)]
                        assert all(int(g['frame'])==fr for g in group)
                        assert [g['joint'] for g in group]==expected
                        if track=='feet':
                            for side in [0,1]:
                                h=group[24+side]
                                toes=[group[20+side],group[22+side]]
                                weights=[float(t['confidence']) for t in toes]
                                def center(axis):
                                    if sum(weights)==0: return ''
                                    return round(sum(w*float(t[axis] or 0) for t,w in zip(toes,weights))/sum(weights),3)
                                out.writerow([fr,h['time_s'],['left','right'][side],h['x'],h['y'],h['confidence'],
                                              center('x'),center('y'),round(sum(weights)/2,5)])
                    assert next(data,None) is None
                if track=='feet':
                    z.writestr('heel-toe/'+name+'.csv',io_data.getvalue())
                    records.append([name,row['action'],meta['frames'],len(meta['missing_frames']),
                                    *[meta['above_threshold'][j] for j in expected]])
        with (dest/'coverage.csv').open('w',newline='') as f:
            w=csv.writer(f)
            w.writerow(['window','action','frames','missing',*expected])
            w.writerows(records)
        z.write(dest/'coverage.csv','coverage.csv')
        z.writestr('README.txt',"""Rushyard film measurements
references.csv indexes the footage. Frame numbers are zero based, end inclusive.
raw/ contains 17-point estimates, boxes, and separate sprint side repairs.
feet/ contains a second pass on the same boxes using Halpe26. Coordinates use input
pixels from the top left, y down. Missing coordinates are blank. Raw scores are
model confidence, not accuracy. Check occlusions, especially at arm crossings.
heel-toe/ uses one heel and one forefoot position per side. The toe is the
score-weighted mean of the big and small toe. Its score averages the two.
coverage.csv counts estimated landmarks at or above 0.40 per window.
observations.csv is the median phase profile after cycle rejection, smoothed.
sprint.csv is the constrained original rig curve, not a recording of any one runner.
""")
    print(len(index),'windows',sum(counts.values()),'frames',dict(counts),'misses',sum(r[3] for r in records))
    print('foot samples >= .4',sum(sum(r[-6:]) for r in records),'of',sum(counts.values())*6)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('--dest',type=Path,default=Path('art/MotionLab'))
    args=p.parse_args()
    deliver(args.root,args.dest)
