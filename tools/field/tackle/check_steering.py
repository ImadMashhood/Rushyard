"""Run keyboard chords via Slate, then hit the same runner with live SOMA."""
import math
import re
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]


def simulate(tag, *options):
    cmd = ['./Play One on One.sh', '-YardOneCheck', '-UseFixedTimeStep', '-FPS=60',
           '-unattended', '-NoCrashDialog', '-nosound', '-stdout', '-FullStdOutLogOutput', *options]
    log = subprocess.run(cmd, cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                         text=True, check=True, timeout=100).stdout
    assert 'SOMA contact channel connected' in log and 'invalid solver response' not in log, tag
    states = {}
    for row in log.splitlines():
        if 'DuelTrace frame=' in row:
            fields = dict(re.findall(r'(\w+)=([.\d,-]+)', row))
            states[int(fields['frame'])] = {k: tuple(map(float,v.split(','))) if ',' in v else int(v)
                                           for k,v in fields.items()}
    assert len(states) >= 350, (tag, len(states))
    # Check rendered hips too. A clipped gameplay coordinate alone can hide
    # a body still being dragged out of the field by the simulation.
    hips = re.findall(r'OnePose frame=\d+ tick=-?\d+ x=([-.\d]+) y=([-.\d]+)',log)
    assert len(hips)==len(states)
    assert all(0 <= float(x) <= 6400.1 and abs(float(y)) <= 1800.1 for x,y in hips), tag
    assert all(abs(s['p'][0])<=18 and 0<=s['p'][1]<=64 for s in states.values()), tag
    return states, log


def chords():
    t,log = simulate('keyboard','-YardKeyCheck','-YardKeyChord','-RenderOffscreen')
    assert 'DuelResult' not in log
    # Same held W, two three-frame steering taps and two longer holds.
    drift = t[56]['p'][0] - t[44]['p'][0]
    assert -.25 < drift < -.04 and abs(t[74]['p'][0])<.02
    assert t[56]['v']==t[74]['v']==(0,6.6)
    for frame,mask,x,y in [(93,3,-1,1),(120,9,1,1),(286,12,1,-1)]:
        vx,vy=t[frame]['v']
        assert t[frame]['keys']==mask
        assert vx*x>4.5 and vy*y>4.5 and abs(abs(vx)-abs(vy))<.01
        assert math.hypot(vx,vy)<6.61
    # Both opposed chords must brake. A direct S -> W must include rest.
    for frame,mask in [(139,5),(240,10)]:
        assert t[frame]['keys']==mask and t[frame]['v']==(0,0)
    assert t[160]['v'][1]<-6 and t[195]['v'][1]>6
    assert any(t[f]['v']==(0,0) for f in range(174,190))
    print('Keyboard chords passed. Side tap displacement', round(drift,3),flush=True)


def collision(case,tick,lane,edge=False):
    tag=f'case {case} tick {tick} lane {lane} edge {edge}'
    opts=['-nullrhi',f'-DuelTest={case}',f'-CutTick={tick}',f'-CutLane={lane}']
    if edge:
        opts.append('-CutEdge')
    t,log=simulate(tag,*opts)
    impact=next(f for f,s in t.items() if s['hit']==1)
    assert 'DuelMove actor=0' in log
    assert log.count("OneHit tick=1 ") == 1, "A settled player was tackled twice"
    last=t[max(t)]
    print(tag, 'impact',impact,'max drift',max(abs(s['p'][0]) for s in t.values()),
          'end',last['p'],'resumed',any(s['resumed'] for s in t.values()),flush=True)
    if edge:
        assert 'DuelResult result=10' in log
        boundary=next(s for s in t.values() if s['p'][0]==-18)
        assert math.dist(last['p'],boundary['p'])<1, "Runner kept driving after the whistle"
    elif case==25:
        assert 'DuelResult result=5' in log and last['p'][1]>=60
        assert abs(last['p'][0])<5
        recovery=next(f for f,s in t.items() if s['recovery'])
        resumed=next(f for f,s in t.items() if s['resumed'])
        assert t[recovery]['v'][1]<3.5 and t[resumed]['v'][1]>5
        for foot in ('left','right'):
            steps=[]
            for row in log.splitlines():
                if 'Stud frame=' not in row or 'actor=3' not in row: continue
                if recovery<int(row.split('frame=')[1].split()[0])<resumed:
                    steps.append(tuple(map(float,row.split(foot+'=')[1].split()[0].split(','))))
            assert any(max(a[2:]+b[2:])<1 and math.dist(a[:2],b[:2])<1
                       for a,b in zip(steps,steps[1:])), foot
        assert math.dist(t[resumed]['v'],t[resumed+1]['v'])<.8
    else:
        assert 'DuelResult' not in log
        assert max(math.dist(t[impact]['p'],s['p']) for f,s in t.items() if f>=impact)<4
        assert last['v']==(0,0) and any(s['resumed'] for s in t.values())
        assert math.dist(last['p'],t[max(t)-30]['p'])<.05


if __name__=='__main__':
    chords()
    collision(22,101,-1.25)
    collision(22,101,-1.25,True)
    collision(25,101,-1.25)
    collision(23,105,.61)
    # A retreat a frame later on the inside line should be brought down.
    t,log=simulate('late retreat','-nullrhi','-DuelTest=23','-CutTick=106','-CutLane=.43')
    assert 'DuelResult result=1 ' in log and not any(s['resumed'] for s in t.values())
    t,log=simulate('buffered spin','-nullrhi','-DuelTest=28','-CutTick=101','-CutLane=-1.25')
    spin=int(re.search(r'DuelMove actor=0 kind=5 .*?frame=(\d+)',log)[1])
    assert spin==1+next(f for f,s in t.items() if s['resumed'])
    assert 'DuelResult result=5 ' in log
    collision(24,99,2.03)
