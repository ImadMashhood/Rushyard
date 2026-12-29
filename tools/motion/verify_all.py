"""Check event coverage, foot limits, and parity between Unreal captures."""
import argparse
from collections import defaultdict
import json
import math
from pathlib import Path

FORMATS={'LabPose2D':42, 'LabSoles':6, 'LabState':18, 'LabAir':29}
EVENTS='phase lead help block spin hurdle shove injury treated passing release late second hit stumble timing'.split()

def read(path):
    records=defaultdict(list)
    for line in path.read_text(errors='replace').splitlines():
        for key,n in FORMATS.items():
            if key+',' in line:
                row=list(map(float,line.split(key+',',1)[1].split(',')))
                if len(row)!=n or not all(math.isfinite(v) for v in row):
                    raise ValueError('Bad telemetry in '+line)
                records[key].append(row)
    for key in FORMATS:
        if key=='LabPose2D':
            if [row[0] for row in records[key]]!=list(range(143)):
                raise ValueError('Incomplete or unordered sprint capture')
            continue
        drills=(3,4) if key=='LabAir' else range(1,19)
        if [(r[0],r[1]) for r in records[key]]!=[(d,i) for d in drills for i in range(143)]:
            raise ValueError('Incomplete or unordered '+key)
    return records

def check(log, other):
    records=read(log)
    if other:
        against=read(other)
        for key in FORMATS:
            for i,(a,b) in enumerate(zip(records[key],against[key])):
                if a!=b: raise ValueError(f'{key} row {i} diverges between captures')
    soles=records['LabSoles']
    z=[x for row in soles for x in row[2:]]
    if min(z)<-.001: raise ValueError('Cleat point below ground')
    rows=records['LabState']
    def times(d,key):
        cutoff=2 if key=='phase' else 0 if key=='block' else 1
        return [int(row[1]) for row in rows if row[0]==d and row[2+EVENTS.index(key)]>=cutoff]
    expected={3:['passing'],4:['passing'],6:['lead','phase'],9:['spin'],10:['hurdle'],
              11:['shove'],12:['block'],13:['lead','spin','stumble'],14:['lead','help','phase'],
              15:['late','second'],16:['lead','release','passing'],17:['injury'],18:['injury','timing','treated']}
    events={}
    for d,keys in expected.items():
        events[d]={}
        for key in keys:
            ticks=times(d,key)
            if not ticks: raise ValueError(f'Drill {d} missing {key}')
            events[d][key]=[ticks[0],ticks[-1]]
    if times(13,'phase') or not (times(6,'lead')[0]<times(6,'phase')[0] and
        times(14,'help')[0]<times(14,'phase')[0] and times(16,'lead')[0]<times(16,'passing')[0]):
        raise ValueError('Wrong contact outcome')
    return {'steps':len(rows), 'drills':18, 'sole_readings':len(z),'minimum_cm':min(z),
        'matched_other_capture':bool(other),'event_first_last_steps':events,
        'scope':'Featured player heel and toe heights, state transitions and capture parity only. No accuracy inference from these checks.'}

if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('log',type=Path)
    cli.add_argument('--compare',type=Path)
    cli.add_argument('--out',type=Path,default=Path('art/MotionLab/DrillAudit.json'))
    args=cli.parse_args()
    result=check(args.log,args.compare)
    args.out.write_text(json.dumps(result,indent=2)+'\n')
    print('Passed',result['steps'],'steps,',result['sole_readings'],'sole heights')
