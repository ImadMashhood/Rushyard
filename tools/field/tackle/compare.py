"""Compare the actual cooked game using the exact same starts for each defender."""
import subprocess, re, json
from entries import ROOT, HOLDOUT

def game(lane,trained,active=False):
    args=['./Play Trained Tackle.sh' if trained else './Play One Tackle.sh',
          '-YardOneCheck',f'-Lane={lane}','-nullrhi','-nosound','-UseFixedTimeStep',
          '-FPS=60','-unattended','-NoCrashDialog','-stdout','-FullStdOutLogOutput']
    if trained and not active: args.append("-YardPassiveLanding")
    log=subprocess.run(args,cwd=ROOT,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,
                       timeout=60,text=True,check=True).stdout
    assert 'SOMA contact channel connected' in log and 'invalid solver response' not in log
    assert f'OneTrial trained={int(trained)}' in log
    assert f'activeLanding={int(trained and active)}' in log
    poses=[(int(t),float(x)) for t,x in re.findall(r'OnePose frame=\d+ tick=(-?\d+) x=([\d.-]+)',log)]
    hits=[dict(re.findall(r'(\w+)=([\d.-]+)',line)) for line in log.splitlines() if 'OneHit tick=' in line]
    assert len(poses)==360
    if lane==1.4:
        assert not hits
        return dict(result='miss')
    first=next(i for i,(t,x) in enumerate(poses) if t>0)
    assert hits and hits[0]['contacts']!='0' and hits[0]['blend']!='1.00'
    down=next((int(row['tick']) for row in hits if row['down']=='1'),None)
    recovered=hits[-1]['resumed']=='1'
    tick=min(down if down else 30,30)
    progress=(poses[first+tick-1][1]-poses[first-1][1])/100
    return dict(result='down' if down else 'recovered' if recovered else 'unresolved',
                first=first,down=down,gripMs=round(1000*int(hits[-1]['grip'])/480),
                forwardM=round(progress,3))
if __name__=='__main__':
    results=[]
    for lane in [-.25,-.50,1.40]+[x for x in HOLDOUT if x not in (-.25,-.50)]:
        a,b=game(lane,False),game(lane,True)
        assert a.get('first')==b.get('first')
        results.append(dict(lane=lane,original=a,trained=b))
        print(results[-1],flush=True)
    (ROOT/'Training/releases/tackle-01/unreal.json').write_text(json.dumps(results,indent=2)+'\n')
