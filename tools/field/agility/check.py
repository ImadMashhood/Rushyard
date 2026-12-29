"""Packaged game checks. Use actual hip transforms, not input vectors."""
import math
import re
import subprocess
from pathlib import Path

root=Path(__file__).resolve().parents[3]
def simulate(case):
    cmd=['./Play One on One.sh','-YardOneCheck',f'-DuelTest={case}','-nullrhi','-nosound',
         '-UseFixedTimeStep','-FPS=60','-unattended','-NoCrashDialog','-stdout','-FullStdOutLogOutput']
    log=subprocess.run(cmd,cwd=root,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,
                       timeout=75,text=True,check=True).stdout
    assert 'SOMA contact channel connected' in log and 'invalid solver response' not in log
    assert log.count('DuelMove actor=')==1
    pose=[dict((k,float(v)) for k,v in re.findall(r'(\w+)=([.\d-]+)',line))
          for line in log.splitlines() if 'OnePose frame=' in line]
    assert len(pose)==(120 if case<20 else 360)
    if case>=20:
        assert ('OneHit tick=1 ' in log)==(case==21)
        assert 'DuelResult result=' in log
        print(case,'defensive dive', 'live contact' if case==21 else 'miss',flush=True)
        return
    side='2' if case==19 else ''
    dx,dy=[(pose[-1][k+side]-pose[0][k+side])/100 for k in ('y','x')]
    z=[row['z'+side] for row in pose]
    angle=math.degrees(math.atan2(dx,dy))
    expected={8:-90,9:180,10:90,19:180}.get(case,45*(case-11))
    assert abs(math.remainder(angle-expected,360))<1
    if case<11:
        assert 1.4<math.hypot(dx,dy)<2.2 and min(z)>55
        assert 'DuelResult' not in log
    else:
        assert 3.35<math.hypot(dx,dy)<3.7 and 19<min(z)<35 and max(z)>99 and z[-1]>87
        assert ('DuelResult result=1 ' in log)==(case!=19)
        assert 'OneHit tick=' not in log
    print(case,round(angle),round(math.hypot(dx,dy),2),'min/max hip cm',round(min(z)),round(max(z)),flush=True)

if __name__=='__main__':
    for case in range(8,22):
        simulate(case)
