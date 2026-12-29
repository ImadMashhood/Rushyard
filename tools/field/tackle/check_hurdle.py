"""Check the packaged drill with a clean jump, defender contact and contact highlights."""
import os
import re
from pathlib import Path
from check_steering import simulate

cases={
    'Clear': ('-DuelTest=29',),
    'Duel': ('-DuelTest=30','-JumpTick=32'),
    'Late': ('-DuelTest=30','-JumpTick=51'),
    'Helmet': ('-DuelTest=2','-RunnerLane=0','-RunnerDive=30'),
    'Chest': ('-DuelTest=2','-RunnerLane=0','-RunnerDive=33'),
    'Rotation': ('-DuelTest=2','-RunnerLane=0','-RunnerDive=35'),
    'Early': ('-DuelTest=2','-RunnerLane=0','-RunnerDive=24'),
    'Big': ('-DuelTest=2','-RunnerLane=0','-RunnerDive=38'),
    'Graze': ('-DuelTest=2','-RunnerLane=.13','-RunnerDive=44'),
    'Wrap': ('-DuelTest=1',),
}


def check(tag, log):
    assert 'invalid solver' not in log and 'SOMA contact channel connected' in log
    # Each launch time changes the actual point of contact. Specific
    # close-ups and the standard momentum shot cannot both start.
    expected={'Helmet':'KNEE / HELMET','Chest':'KNEE / CHEST',
              'Rotation':'OVER THE TOP','Late':'UPENDED'}
    if tag in expected: assert 'Impact camera '+expected[tag] in log,tag
    if tag=='Helmet':
        assert 'DuelInjury actor=10' in log
        worker=Path(log.splitlines()[0].split()[-1]).read_text()
        assert not re.search(r'rise \[-1, [0-9]',worker)
        rise=re.search(r'rise \[(\d+), (\d+)\]',worker)
        assert rise and int(rise[2])>=int(rise[1])+70 and 'pump 1' not in worker
    if tag in ('Helmet','Chest','Rotation','Early'):
        assert re.search(r'RunnerMove frame=\d+ kind=6 ',log),tag
    assert log.count('HitStick trigger')==int(tag=='Big'),tag
    if tag in ('Big','Late','Graze','Wrap','Helmet','Chest','Rotation'):
        assert 'DuelResult result=1 ' in log,tag
    else:
        assert 'DuelResult result=5 ' in log,tag
    if tag in ('Clear','Duel','Late'):
        assert log.count('DuelMove actor=0 kind=6')==1
        if tag=='Clear':
            assert 'OneHit tick=' not in log
            z={int(f):float(h) for f,h in re.findall(r'OnePose frame=(\d+) .*? z=([.\d]+)',log)}
            assert 150<max(z.values())<180 and 85<z[102]<110
            soles=[]
            for row in log.splitlines():
                if 'Stud frame=' in row and 'actor=3' in row:
                    studs=[float(v) for foot in ('left','right')
                           for v in row.split(foot+'=')[1].split()[0].split(',')[2:]]
                    soles.append(min(studs))
            assert max(soles)>95 and min(soles)>-2, (max(soles),min(soles))
        if tag=='Duel':
            assert 'OneHit tick=1 ' in log and 'resumed=1' in log
            weights=[float(w) for w in re.findall(r'OneHit tick=.*?recovery=1 .*?blend=([.\d]+)',log)]
            assert 19<=sum(0<w<1 for w in weights)<=21 and max(abs(a-b) for a,b in zip(weights,weights[1:]))<.09
    print(tag,'passed')


if __name__=='__main__':
    os.environ['RUSH_WRAP_AUDIT']='1'
    for tag,opts in cases.items():
        _,log=simulate(tag,'-nullrhi','-YardWindowTest',*opts)
        check(tag,log)
