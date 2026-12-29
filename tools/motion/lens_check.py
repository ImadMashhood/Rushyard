"""Verify frame identity across cameras and check both palm proxies on catches."""
import json
from pathlib import Path
import sys

def rows(path, event):
    marker = event+','
    with path.open(errors='replace') as f:
        return [tuple(map(float,line.split(marker)[1].split(','))) for line in f if marker in line]

def check(folder):
    anchor = folder / 'revised-1.log'
    trace = rows(anchor,'LensTrace')
    assert len(trace)==432 and all(r[:2]==divmod(i,144) for i,r in enumerate(trace))
    grips = rows(anchor,'LensGrip')
    pre = []
    for camera in range(1,4):
        path = folder / f'revised-{camera}.log'
        assert rows(path,'LensTrace')==trace, f'Camera {camera} changed a play'
        assert rows(path,'LensGrip')==grips, f'Camera {camera} changed a grip'
        original = folder / f'current-{camera}.log'
        if original.exists():
            assert rows(original,'LensTrace')==trace, f'Play changed from baseline {camera}'
            pre.append(camera)
    samples = {int(r[0]):r for r in grips}
    result = []
    for tick,actor,wrap,end in ((51,1,72,96),(208,3,216,232),(383,2,388,405)):
        assert trace[tick-1][3] and not trace[tick][3] and trace[tick][2]==actor
        assert trace[wrap-1][4]<0 and trace[wrap][4]==7+actor
        assert trace[end-1][6]==1 and trace[end][6]==2
        farthest=max(max(samples[i][4:6]) for i in range(tick,tick+6))
        assert farthest<13
        result.append(dict(possession_frame=tick,wrap_frame=wrap,whistle_frame=end,
                           max_palm_to_ball_first_six_ticks_cm=farthest))
    return dict(ticks_per_camera=len(trace),matched_cameras=3,baseline_cameras=pre,
                scope='Zero-based reel frames. Matching rounded simulation and ball traces. Palm proxies measure distance to ball center, without finger or mesh collision tests.',plays=result)

if __name__=='__main__':
    print(json.dumps(check(Path(sys.argv[1])),indent=2))
