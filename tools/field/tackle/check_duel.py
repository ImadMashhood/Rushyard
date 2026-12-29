"""Scripted input checks for the packaged single-tackle and playable modes."""
from pathlib import Path
import re, subprocess, json

ROOT=Path(__file__).resolve().parents[3]

def run(case=0,lane=-.25):
    command=['./Play Trained Tackle.sh','-YardOneCheck',f'-DuelTest={case}',f'-Lane={lane}',
             '-nullrhi','-nosound','-UseFixedTimeStep','-FPS=60','-unattended',
             '-NoCrashDialog','-stdout','-FullStdOutLogOutput']
    log=subprocess.run(command,cwd=ROOT,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,
                       text=True,timeout=60,check=True).stdout
    assert 'activeLanding=1' in log and 'SOMA contact channel connected' in log
    assert 'invalid solver response' not in log
    assert log.count('OnePose frame=')==(460 if case==6 else 360)
    result=re.search(r'DuelResult result=(\d+) seat=(\d+)',log)
    hits=[dict(re.findall(r'(\w+)=([\d./-]+)',row)) for row in log.splitlines() if 'OneHit tick=' in row]
    summary={'case':case,'lane':lane if case==0 else None}
    if hits:
        summary['endHipM']=[float(v) for v in hits[-1]['hip'].split('/')]
    if case in (1,2,3,4,7):
        assert result and tuple(map(int,result.groups()))=={1:(1,0),2:(5,1),3:(5,2),4:(10,2),7:(5,0)}[case]
        summary['outcome']={1:'tackle',5:'touchdown',10:'out'}[int(result[1])]
    if case==0 and lane==1.4:
        assert not hits
        summary['outcome']='miss'
    if case==1 or (case==0 and lane in (-.25,.32)):
        assert hits[-1]['down']=='1' and min(summary['endHipM'])>.85
        assert not any(h['resumed']=='1' for h in hits)
        summary['outcome']='tackle and stand'
    if case in (1,7):
        assert 'DuelCommit' not in log and hits
        timing=[tuple(map(float,m)) for m in re.findall(r'WrapCheck frame=\d+ eta=([.\d]+) load=([.\d]+)',log)]
        assert any(eta<=.5 and load>0 for eta,load in timing)
        assert all(eta<=.5 or load==0 for eta,load in timing)
        assert any(float(h['grip'])>0 for h in hits)
    if case==6:
        assert hits and hits[-1]['down']=='1' and min(summary['endHipM'])>.85
        summary['outcome']='standing wrap and staggered rise'
    if case==7 or (case==0 and lane in (-.50,.80)):
        recovering=[h for h in hits if h['recovery']=='1']
        first=next(j for j,h in enumerate(recovering) if float(h['blend'])<1.)
        ticks=30 if case else 60
        steady=recovering[first-ticks+1:first+1]
        assert [int(h['stable']) for h in steady]==list(range(1,ticks+1))
        assert int(steady[-1]['tick'])-int(steady[0]['tick'])==ticks-1
        assert any(h['resumed']=='1' and h['blend']=='0.00' for h in recovering)
        summary['steadyFrom']=int(steady[0]['tick'])
        summary['blendFrom']=int(steady[-1]['tick'])
        if case==7:
            assert 'DuelRejoin stable=51' in log
            summary['defenderRejoined']=True
    return summary

if __name__=='__main__':
    checks=[]
    for case,lane in [(6,0),(7,0),(0,-.5),(0,.8),(0,-.25),(0,.32),(0,1.4),(1,0),(2,0),(3,0),(4,0)]:
        checks.append(run(case,lane))
        print(checks[-1],flush=True)
    (ROOT/'Training/releases/tackle-01/duel.json').write_text(json.dumps(checks,indent=2)+'\n')
