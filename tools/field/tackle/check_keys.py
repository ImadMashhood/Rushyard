"""Check keyboard movement via Slate and the solo defense camera in packaged UE."""
import re
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]


def check(log, defense):
    assert "invalid solver response" not in log
    poses = {}
    for frame, seat, x, y, dx, dy in re.findall(
        r"DuelState frame=(\d+) seat=(\d+) run=([.\d-]+),([.\d-]+) def=([.\d-]+),([.\d-]+)", log
    ):
        if int(seat) == (1 if defense else 2):
            poses.setdefault(int(frame), (float(dx), float(dy)) if defense else (float(x), float(y)))
    actor = 10 if defense else 3
    facing = {int(f):float(yaw) for f,yaw in re.findall(
        rf"DuelFacing frame=(\d+) actor={actor} yaw=([.\d-]+)",log.split("OneTrial trained=1")[1])}
    for sample in (50,120,180) if defense else (50,120,180,250):
        assert abs(abs(facing[sample])-(180 if defense else 0)) < 1, (sample,facing)
    sign = -1 if defense else 1
    assert sign*(poses[90][1]-poses[30][1])>2
    assert sign*(poses[150][0]-poses[90][0])<-2
    assert sign*(poses[210][1]-poses[150][1])<-2
    if defense:
        view=re.search(r"DuelView seat=1 facing=-1 eye=([.\d]+) def=([.\d]+) keys=1", log)
        assert view and float(view[1])>float(view[2])
        assert log.count("OneTrial trained=1") == 2  # Fresh D press after score
        replay=log.rsplit('OneTrial trained=1',1)[1]
        right=re.search(r'DuelState frame=60 seat=1 .* def=([.\d-]+),',replay)
        assert right and float(right[1]) < 1.0
        assert re.search(r"DuelView seat=1 facing=-1 .* keys=9", replay)
    else:
        assert poses[270][0] - poses[210][0] > 2  # D
        assert all(a > b + 1 for a, b in zip(poses[330], poses[270]))  # W+D
    print('defender' if defense else 'runner', 'keyboard check passed')


if __name__ == '__main__':
    base = ['./Play One on One.sh', '-YardOneCheck', '-YardKeyCheck', '-RenderOffscreen',
                '-UseFixedTimeStep', '-FPS=60', '-unattended', '-nosound', '-stdout', '-FullStdOutLogOutput']
    for defense in (False, True):
        args = base.copy()
        if defense:
            args.append('-YardKeyDefense')
        log = subprocess.run(args, cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                             timeout=90, text=True, check=True).stdout
        check(log, defense)

    log = subprocess.run(base+['-YardKeyAgility'], cwd=ROOT, stdout=subprocess.PIPE,
                         stderr=subprocess.STDOUT, timeout=90, text=True, check=True).stdout
    assert [(int(k),float(x),float(y)) for k,x,y in
            re.findall(r'DuelMove actor=0 kind=(\d) axis=([.\d-]+),([.\d-]+)',log)]==[
        (1,-1,0),(2,0,-1),(3,1,0),(4,-.707,-.707)]
    assert 'DuelResult result=1' in log
    assert 'frame=191 ' in next(l for l in log.splitlines() if 'DuelMove actor=0 kind=4' in l)
    print('Mouse dive passed, F ignored')
    log = subprocess.check_output(base+['-YardKeyFootwork'], cwd=ROOT,
                                  stderr=subprocess.STDOUT,text=True,timeout=90)
    moves = re.findall(r'DuelMove actor=0 kind=(\d).*?side=(-?\d+)', log)
    assert moves==[('1','-1'),('2','0'),('3','1'),('5','-1'),('5','1')], moves
    for k,sign in [('left',1),('right',-1)]:
        start=int(re.search(r'DuelMove actor=0 kind=5 .*?side='+str(-sign)+r' frame=(\d+)',log)[1])
        studs=[line for line in log.splitlines() if 'Stud frame=' in line and 'actor=3' in line]
        toes=[]
        for frame in range(start,start+7):
            row=next(line for line in studs if f'frame={frame} ' in line)
            toes.append(tuple(map(float,row.split(k+'=')[1].split()[0].split(','))))
        assert max(abs(v[dim]-toes[0][dim]) for dim in (0,1) for v in toes)<1
        assert sign*float(row.split('spin=')[1].split()[0])>10
    print('Both Shift orders, outward spins and seven-frame planted pivots passed')
    log = subprocess.check_output(base+['-YardKeyDefense','-YardChase'], cwd=ROOT,
                                  stderr=subprocess.STDOUT,text=True,timeout=90)
    assert re.search(r"DuelView seat=1 facing=-1 .* keys=1",log)
    assert not re.search(r"DuelView seat=1 facing=1 ",log)
    assert 'DuelMove actor=1 kind=4' in log
    print('Free view held its heading through a pass. Defender click launched a dive.')
