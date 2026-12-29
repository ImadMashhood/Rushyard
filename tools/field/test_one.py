"""Smoke test the isolated cooked Unreal build and its live controller."""
from pathlib import Path
import re
import subprocess

ROOT=Path(__file__).resolve().parents[2]


def test_lane(lane,expect):
    args=['./Play One Tackle.sh','-YardOneCheck','-nullrhi','-nosound','-UseFixedTimeStep',
          '-FPS=60','-unattended','-NoCrashDialog','-stdout','-FullStdOutLogOutput']
    if lane is not None: args.append('-Lane='+str(lane))
    log=subprocess.run(args,cwd=ROOT,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,
                       timeout=60,text=True,check=True).stdout
    assert 'SOMA contact channel connected' in log and 'invalid solver response' not in log
    hits=[line for line in log.splitlines() if 'OneHit tick=' in line]
    poses=[(int(t),float(x)) for t,x in re.findall(r'OnePose frame=\d+ tick=(-?\d+) x=([\d.-]+)',log)]
    assert len(poses)==360
    if expect=='miss':
        assert not hits and all(t==-1 for t,_ in poses)
        print('Miss kept the running animation')
        return
    entry=next(i for i,(t,_) in enumerate(poses) if t>=0)
    assert 0 < poses[entry][1]-poses[entry-1][1] < 14
    assert 'calls=1/1' in hits[0] and 'contacts=0 ' not in hits[0]
    assert any('blend=1.00' in row for row in hits)
    if expect=='down':
        assert 'grip=0 ' not in hits[-1] and 'down=1' in hits[-1]
        assert not any('resumed=1' in row for row in hits)
    if expect=='recovered':
        assert any('stable=60 ' in row for row in hits)
        assert 'down=0' in hits[-1] and 'resumed=1' in hits[-1] and 'blend=0.00' in hits[-1]
        assert abs(poses[-1][1]-poses[-2][1]-9)<.1
    print(expect,'touch frame',entry,hits[-1].split('OneHit ')[-1])


if __name__=='__main__':
    test_lane(None,'down')
    test_lane(-.50,'recovered')
    test_lane(1.40,'miss')
