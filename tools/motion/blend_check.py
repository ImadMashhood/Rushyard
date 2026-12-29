"""Compare rendered, post-constraint body motion on identical 60 Hz lab drills."""
import json,math,sys
from pathlib import Path
from statistics import mean

def load(path):
    result=[]
    for line in Path(path).read_text(errors="replace").splitlines():
        if 'BlendAudit,' in line:
            d,t,*j=map(float,line.split('BlendAudit,')[-1].split(','))
            assert (d,t)==(len(result)//143+1,len(result)%143)
            assert len(j)==25 and all(math.isfinite(x) for x in j)
            result.append(j[:1]+j[2:])
    assert len(result)==18*143
    return result

def measure(frames):
    # Exclude initialization. Each sample is the largest local rotation
    # step on this tick, including mesh root orientation.
    peaks=[max(row) for i,row in enumerate(frames) if i%143]
    travel=sum(sum(row) for row in frames)
    return dict(ticks=len(peaks),peak=round(max(peaks),2),p99=round(sorted(peaks)[int(.99*len(peaks))],2),
        mean_peak=round(mean(peaks),2),steps_over_45=sum(x>45 for x in peaks),total_degrees=round(travel,1))

def compare(a,b):
    return dict(raw=measure(a),blended=measure(b))

if __name__=='__main__':
    raw,mixed=map(load,sys.argv[1:3])
    report=compare(raw,mixed)
    report['drills']={i+1:compare(raw[i*143:i*143+143],mixed[i*143:i*143+143]) for i in range(18)}
    print(json.dumps(report,indent=2))
