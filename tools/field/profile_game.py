"""Offline, uncapped packaged benchmarks. Leaves the user's launcher settings intact."""
import re
import csv
import sys
import time
import subprocess
import statistics
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT = Path.home()/'.cache/rushyard-athlete/frame-times'
OUT.mkdir(exist_ok=True, parents=True)
COMMON = ['-windowed','-ResX=1600','-ResY=900','-RenderOffscreen','-sm5','-noraytracing',
          '-NoVSync','-NoSplash','-unattended','-nop4','-NoCrashDialog','-stdout',
          '-FullStdOutLogOutput','-csvCaptureFrames=800','-csvCategories=Basic,Exclusive',
          '-ini:Engine:[SystemSettings]:r.PSOPrecaching=0,[SystemSettings]:r.PSOPrecache.ProxyCreationStrategy=0',
          '-ExecCmds=t.MaxFPS 0,stat unit']


def measure(name, args):
    game=ROOT/'Builds'/'OneHit'/'Linux/Rushyard.sh'
    launcher=['tools/field/with-contact.sh']
    path=OUT/(name+'.log')
    with path.open('w') as log:
        subprocess.run([*launcher,game,*COMMON,*args],cwd=ROOT,stdout=log,
                       stderr=subprocess.STDOUT,check=True,timeout=240)
    text=path.read_text(errors='replace')
    assert 'Practice check complete' in text and 'SOMA contact channel connected' in text, path
    rows=[(int(k),float(t)) for k,t in re.findall(r'DrillTiming frame=\d+ mode=(\d+) ms=([.\d]+)',text)][96:]
    for k,label in enumerate(['Normal','Flight','Contact','All']):
        a=sorted(t for mode,t in rows if k==3 or k==mode)
        if a:
            print(f'{label} n={len(a)} FPS={1000/statistics.mean(a):.2f} median={statistics.median(a):.2f} ms '
                  f'p95={a[int(.95*len(a))]:.2f} ms p99={a[int(.99*len(a))]:.2f} ms')


def report_skill(folder):
    text = (folder/'log').read_text(errors='replace')
    if 'SOMA contact channel connected' not in text or re.search(r'LogTemp: Error:.*SOMA', text):
        raise RuntimeError(f'Incomplete SOMA timing capture in {folder}')
    print(folder)
    def report(label, times):
        a = sorted(times)
        if a:
            print(f'{label:18} {len(a):4} frames   mean {statistics.mean(a):5.2f} ms   '
                  f'p50 {statistics.median(a):5.2f}   p95 {a[int(.95*len(a))]:5.2f}   '
                  f'p99 {a[int(.99*len(a))]:5.2f}   over 60 FPS budget {sum(v>1000/60 for v in a)}')
    samples = re.findall(r'DrillTiming frame=\d+ mode=(\d+) ms=([.\d]+)', text)[96:]
    if not samples:
        raise RuntimeError('No practice frame timing samples')
    for key, label in enumerate(('Other', 'Flight', 'Active pair', 'All')):
        report(label, (float(t) for mode,t in samples if key==3 or int(mode)==key))
    csv.field_size_limit(10000000)
    for path in folder.glob('Saved/Profiling/CSV/*.csv'):
        with path.open() as f:
            rows=list(csv.DictReader(f))[96:2890]
        for key in ('FrameTime','GameThreadTime','GPUTime','RenderThreadTime','RHIThreadTime'):
            report(key, (float(row[key]) for row in rows if row.get(key)))


def skills():
    folder = OUT / time.strftime('skills-%Y%m%d-%H%M%S')
    folder.mkdir()
    args = [a for a in COMMON if not a.startswith(('-ResX','-ResY','-csvCaptureFrames'))]
    args += ['-ResX=1280','-ResY=720','-csvCaptureFrames=2900','-YardDuel','-YardOneHit',
             '-YardTrained','-YardThrows','-YardThrowsCheck','-SkillCheck','-Covered','-DrillTiming']
    with (folder/'log').open('w') as log:
        subprocess.run(['tools/field/with-contact.sh','Builds/OneHit/Linux/Rushyard.sh',
                        '-UserDir='+str(folder),*args], cwd=ROOT, stdout=log,
                       stderr=subprocess.STDOUT, check=True, timeout=190)
    subprocess.run([sys.executable,'tools/check-skill-practice.py',folder/'log'],cwd=ROOT,check=True)
    report_skill(folder)


if __name__=='__main__':
    if sys.argv[1:]==['--skills']:
        sys.exit(skills())
    if sys.argv[1:2]==['--report']:
        for folder in sys.argv[2:]:
            report_skill(Path(folder))
        sys.exit(0)
    measure('routes',['-YardDuel','-YardOneHit','-YardTrained','-YardThrows',
                      '-YardThrowsCheck','-Covered','-ScrimmageCheck','-DrillTiming'])
    print('Logs saved in', OUT)
