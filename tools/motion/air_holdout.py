"""Compare a single drill with independent wrist trajectories around the annotated event."""
import argparse
import csv
import io
import json
from pathlib import Path
import statistics
import zipfile
from air_calibrate import lab, hold
from air_check import read, measure, N

def project(archive, start, frame, side):
    source = archive.read(f'raw/qb-{start:06d}/joints.csv').decode()
    obs = {}
    for row in csv.DictReader(io.StringIO(source)):
        if int(row['frame'])==frame and float(row['confidence'])>=.4:
            obs[row['joint']] = float(row['y'])
    try:
        shoulder = (obs['right_shoulder']+obs['left_shoulder'])/2
        pelvis = (obs['right_hip']+obs['left_hip'])/2
        wrist = obs[side+'_wrist']
    except KeyError:
        return None
    return 50*(shoulder-wrist)/(pelvis-shoulder) if pelvis-shoulder>12 else None

def compare(log, output):
    samples = read(log)
    timing = measure(samples)
    checks = []
    errors = {'release':[], 'catch':[]}
    with zipfile.ZipFile(lab/'Tracking.zip') as z:
        for row in csv.DictReader((lab/'events.csv').open()):
            event = row['event']
            start = int(row['start'])
            if event not in errors or start not in hold: continue
            throwing = event=='release'
            center = timing['release_last_held_tick'] if throwing else N+timing['first_possession_tick']
            sides = ('right',) if throwing else ('left','right')
            for offset in range(-5,6):
                # Reference is 30000/1001 fps. Nearest 60 Hz step at each time
                # differs by at most .17 ms over this event window.
                step = center+2*offset
                sample = samples[step]
                shoulder = (sample['shoulder_l'][2]+sample['shoulder_r'][2])/2
                frame = int(row['frame'])+offset
                for side in sides:
                    ref = project(z,start,frame,side)
                    live = (sample['wrist_'+side[0]][2]-shoulder)*50/49.8
                    delta = abs(live-ref) if ref is not None else None
                    if delta is not None: errors[event].append(delta)
                    checks.append([event,start,row['visibility'],frame,offset,int(sample['tick']),side,ref,live,delta])
    if any(not e for e in errors.values()): raise ValueError('Insufficient test coverage')
    output.mkdir(parents=True,exist_ok=True)
    with (output/'AirHoldout.csv').open('w',newline='') as f:
        writer = csv.writer(f)
        writer.writerow('event window cue_visibility frame offset tick wrist reference_height game_height absolute_difference'.split())
        writer.writerows(checks)
    stats = {}
    for event,values in errors.items():
        stats[event] = dict(valid=len(values),available=sum(r[0]==event for r in checks),
                            mean_absolute_difference=round(statistics.mean(values),3),
                            median_absolute_difference=round(statistics.median(values),3))
    stats['scope']='Vertical wrist offset from shoulder center only. 50-unit torso. Single right-pass play vs four excluded events. 2D projection error and uncertain cue times remain. No time warping.'
    result=json.dumps(stats,indent=2)
    (output/'AirHoldout.json').write_text(result+'\n')
    print(result)

if __name__=='__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('log',type=Path)
    cli.add_argument('--out',type=Path,default=lab)
    args=cli.parse_args()
    compare(args.log,args.out)
