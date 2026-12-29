"""Verify the five Unreal/worker outcomes before encoding the phone reel."""
from pathlib import Path
import sys, re, subprocess
frames=Path(sys.argv[1])
log=Path(sys.argv[2]).read_text()
out=Path(__file__).resolve().parents[2]/"docs/screenshots/Pro/tackles"
out.mkdir(exist_ok=True,parents=True)
assert "SOMA contact channel connected" in log and "SOMA transfer failed" not in log
shots={}
for line in log.splitlines():
    if "ContactTake " in line:
        index=int(line.split("ContactTake ")[1][0])
        row={k:float(v) for k,v in re.findall(r"(\w+)=([-0-9.]+)",line)}
        shots.setdefault(index,[]).append(row)
assert len(shots)==5
for i in [1,2,3]:
    end=shots[i][-1]
    assert end['wrap'] and end['down'] and not end['escape']
assert shots[1][-1]['closing']<shots[2][-1]['closing']<shots[3][-1]['closing']
assert 'crush=1' in log and 'trackingEnded=1/0' in log
miss=shots[4][-1]
assert miss['miss'] and not miss['wrap'] and not miss['down'] and miss['weight']==0
rec=shots[5]
assert rec[-1]['escape'] and not rec[-1]['down'] and rec[-1]['weight']==0
markers=re.findall(r'Recovery (start|steady|done) tick=(\d+) calls=(\d+)',log)
assert [x[0] for x in markers]==['start','steady','done']
assert int(markers[0][2])<int(markers[1][2])<int(markers[2][2])
assert re.search(r'Recovery steady.*height=',log)
assert max(row['steady'] for row in rec)>=8
print('Recovery',markers)
codec=['-c:v','libx264','-preset','fast','-crf','16','-threads','5','-pix_fmt','yuv420p','-movflags','+faststart']
def run(*args):
    subprocess.run(['ffmpeg','-hide_banner','-loglevel','error','-y',*args],check=True)
names=[]
for i in range(1,6):
    count=int(shots[i][-1]['frame'])+1
    start=frames/f'Rep{i}-000.png'
    assert all((frames/f'Rep{i}-{n:03d}.png').stat().st_mtime>=start.stat().st_mtime for n in range(count))
    dest=out/f'{i}.mp4'
    run('-framerate','30','-i',frames/f'Rep{i}-%03d.png','-frames:v',str(count),*codec,dest)
    names.append(dest.name)
    print(i,count,shots[i][-1])
subprocess.run(['ffmpeg','-hide_banner','-loglevel','error','-y','-f','concat','-safe','0',
                '-protocol_whitelist','file,pipe','-i','pipe:0','-c','copy','-movflags','+faststart',out/'all.mp4'],
               input=''.join(f"file 'file:{out/name}'\n" for name in names).encode(), check=True)
