"""Build review tracks separately from the runtime. Only attach redistribution-cleared frames."""
from pathlib import Path
import csv, io, json, zipfile, subprocess, sys
from fractions import Fraction
from functools import lru_cache
from catalog import CATCHES, GESTURES
import numpy as np
root=Path(__file__).resolve().parents[2]
out=Path(sys.argv[1])
cache=Path.home()/'.cache/rushyard-athlete'
lab=root/'art/MotionLab'
out.mkdir(exist_ok=True,parents=True)
def read(n):return json.loads((lab/(n+'.json')).read_text())
moves=read('FieldSequences')
hands=read('ReceiverFilm')
expressions=read('Expressions')
assert len(hands['source'])==len(hands['mirrored'])==len(CATCHES), 'Rebuild the 24 receiver sources first'
refs=dict(gesture={f'RY{i:03}':expressions[f'RY{i:03}'] for i in GESTURES},
          passage=hands['tracks'],catch=hands['source'],mirror=hands['mirrored'],take={})
tracks=refs['take']
def rows(path):return csv.DictReader(io.StringIO(z.read(path).decode()))
def point(r,p='',q='confidence'):
    return [round(float(r[p+k]),2) for k in ['x','y']]+[round(float(r[p+q]),3)]
with zipfile.ZipFile(lab/'Tracking.zip') as z:
    for d in moves['dash']:
        first=d['first'];k=d['take'];name=f'dash-{k:06d}'
        frames=[[[0,0,0] for j in range(26)] for _ in range(d['count'])]
        for r in rows(f'raw/{name}/joints-corrected.csv'):
            i=int(r['frame'])-first
            if 0<=i<len(frames):frames[i][hands['joints'].index(r['joint'])]=point(r)
        for r in rows(f'heel-toe/{name}.csv'):
            i=int(r['frame'])-first
            if 0<=i<len(frames):
                s=int(r['side']=='right')
                for j,p in [(20,'toe_'),(24,'heel_')]:frames[i][j+s]=point(r,p,'score')
        tracks[k]=dict(d,frames=frames,title='40-yard sprint',url=f'https://www.youtube.com/watch?v=OTnZ1UhZeZI&t={int(first/d["fps"])}s')
army='https://www.dvidshub.net/video/629070/army-football-b-roll-2'
fisu='https://commons.wikimedia.org/wiki/File:100_metres_hurdles.webm'

@lru_cache(maxsize=32)
def clock(path):
    stream=json.loads(subprocess.check_output(['ffprobe','-loglevel','error','-select_streams','v:0',
        '-show_entries','stream=r_frame_rate,avg_frame_rate,nb_frames','-of','json',path]))['streams'][0]
    # Accurate input seeks below use the source video clock. Restrict them
    # to the constant-frame-rate local cameras used by the two extractors.
    assert Fraction(stream['r_frame_rate'])==Fraction(stream['avg_frame_rate']),path
    return float(Fraction(stream['r_frame_rate'])),int(stream['nb_frames'])

def filmstrip(d,collection):
    if not d.get('video') or d.get('cleared') is not True:return
    video=int(d['video'])
    assert d['url'].startswith(f'https://www.dvidshub.net/video/{video}/'),d['url']
    first=int(d['first']); n=len(d['frames'])
    assert n>1 and first>=0
    # Unmodified sheet coordinates. A 4K detector uses 4K pixel positions,
    # even though the packed source sheet only contains review thumbnails.
    d.setdefault('width',1024); d.setdefault('height',576)
    cols=max(6,(n+24)//25)
    assert cols<=16, 'Split long source takes before exporting'
    name=f'dvids-{video}-{first}-{n}.jpg'
    dest=out/name
    if not dest.exists():
        src=cache/'film-evidence'/collection/f'{video}.mp4'
        if not src.exists():
            print('No local film, retaining tracked samples for',name)
            return
        fps,count=clock(src)
        assert first+n<=count and abs(d['fps']-fps)<.08,(name,d['fps'],fps)
        # Seek between the previous frame and first. The decoder discards
        # the pre-roll rather than rounding the seek up to the following frame.
        filters=f'trim=end_frame={n},scale=512:288,tile={cols}x{(n+cols-1)//cols}:nb_frames={n}'
        tmp=dest.with_suffix('.tmp.jpg')
        subprocess.run(['ffmpeg','-loglevel','error','-y','-threads','3','-ss',
            f'{max(0,first-.25)/fps:.8f}','-i',src,'-map','0:v:0','-an','-filter_threads','2',
            '-vf',filters,'-frames:v','1','-q:v','4','-update','1',tmp],check=True)
        tmp.replace(dest)
    d['sheet']=name
    d['cols']=cols

for d in refs['gesture'].values():
    filmstrip(d,'exp')
for i in sorted(set(refs['catch'])):
    filmstrip(refs['passage'][i],'receiving')

def sheet(d):
    video=cache/('tackle/air/race.webm' if d['url']==fisu else 'film-evidence/629070.mp4')
    # Original frame index matters, including in slow replay. No audio or overlaid poses.
    key='track'+str(abs(d['take']))+('-lane' if d['url']==fisu else '')+'.jpg'
    if not (out/key).exists():
        if not video.exists():return
        f=d['first'];n=len(d['frames'])
        # The detector saw a native 1024 x 576 lane crop of the 1080p hurdle video.
        crop='crop=1024:576:0:190,' if d['url']==fisu else ''
        filters=f"select='between(n,{f},{f+n-1})',{crop}scale=512:288,tile=6x{(n+5)//6}:nb_frames={n}"
        subprocess.run(['ffmpeg','-loglevel','error','-y','-threads','3','-i',video,'-an','-vf',filters,'-frames:v','1','-q:v','3','-update','1',out/key],check=True)
    d['sheet']=key
for d in moves['moves']+[dict(take=k,source=s,first=a,count=b-a+1,fps=30000/1001) for k,s,a,b in [
        (-9,'carrier',2087,2168),(-10,'drive',3696,3722),(-11,'contest',2852,2884),(-12,'rise',5098,5163)]]:
    k=d['take'];kind=d['source'];first=d['first']
    file='field/'+kind if k<=-9 else 'hurdle/race' if k==-8 else 'agility/'+kind
    x=np.load(root/'Training/references'/(file+'.npz'))
    a=first-int(x['ids'][0])
    frames=x['observed'][0,a:a+d['count']].astype(float).round(3)
    assert len(frames)==d['count']
    video='PGhk3qIfV90' if k==-4 else 'Kf4UCoh5qvQ'
    url=army if k<=-7 else f'https://www.youtube.com/watch?v={video}&t={int(first/d["fps"])}s'
    if k==-8:url=fisu
    entry=dict(d,title=kind.capitalize(),frames=frames.tolist(),url=url)
    if url in (army,fisu):sheet(entry)
    tracks[k]=entry
pad=Path(sys.argv[2])/'147.pad'
if pad.exists():refs['carrier']=np.fromfile(pad,dtype='f').astype(float).round(2).tolist()
tmp=out/'sources.json.next'
tmp.write_text(json.dumps(refs,separators=(',',':'),allow_nan=False))
tmp.replace(out/'sources.json')
print(len(tracks),'field tracks,',len(refs['gesture']),'expression and kick mappings,',len(refs['passage']),'ball tracks')
