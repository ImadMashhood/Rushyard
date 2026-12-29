"""Read measured joints with their original film frame numbers and confidence."""
from pathlib import Path
from collections import defaultdict
from zipfile import ZipFile
import re, csv, json, io, subprocess, sys, runpy
from PIL import Image, ImageDraw
HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[2]
OUT=ROOT/'AnimationLibrary/hand'
FILM=Path('/tmp/rymotion')
SOURCE=ROOT/'art/MotionLab'
raw=json.loads((ROOT/'Training/references/skills/football.json').read_text())
poses=defaultdict(dict)
for c in raw['clips']:
    for fr in c['frames']:
        poses[c['source']][fr['t']]=fr['poses']
def extract():
    for fi,dr in [('Tracking.zip','feet/'),('ShuttleTracks.zip','soles/')]:
        with ZipFile(SOURCE/fi) as z:
            for name in z.namelist():
                if not name.startswith(dr) or not name.endswith('/joints.csv'):continue
                stem=name.split('/')[1].split('-')[0]
                data=defaultdict(list)
                for row in csv.DictReader(io.StringIO(z.read(name).decode())):
                    data[int(row['frame'])].append([round(float(row['x'] or 0),1),round(float(row['y'] or 0),1),round(float(row['confidence']),2)])
                for frame,pts in data.items():
                    assert len(pts)==26
                    poses[stem][frame]=[pts]
    poses['combine']=poses['rb']
def parse(ref):
    stem,start,end=re.fullmatch(r'([A-Za-z0-9]+):(\d+)-(\d+)',ref).groups()
    return stem,int(start),int(end)
def reftrack(ref):
    stem,start,end=parse(ref)
    out=[]
    for frame in range(start,end+1):
        bodies=poses[stem].get(frame,[])
        out.append([[[x,y] if conf>=.4 else None for x,y,conf in pts] for pts in bodies])
    return out
def stemfile(ref):
    return ref.replace(':','-')
def save(ref):
    pts=reftrack(ref)
    (OUT/f'ref-{stemfile(ref)}.js').write_text('loadStudy('+json.dumps(ref)+','+json.dumps(pts,separators=(',',':'))+');')
    return sum(any(any(x) for x in y) for y in pts)
EDGES=[(17,18),(18,19),(5,6),(5,11),(6,12),(11,12),(5,7),(7,9),(6,8),(8,10),(11,13),(13,15),(12,14),(14,16),(15,24),(16,25),(24,20),(25,21),(0,18)]
def proof(ref):
    # Local-only evidence for reviewers. Separate images of film and measured joints.
    stem,start,end=parse(ref)
    media=FILM/('football' if stem.isdigit() else 'film')/(('rb' if stem=='combine' else stem)+'.mp4')
    fps=60 if stem=='947542' else 30000/1001
    dest=Path('/tmp/hand-sheets')
    dest.mkdir(exist_ok=True)
    path=dest/(stemfile(ref)+'.jpg')
    if path.exists():return
    ticks=[round(i*(end-start)/4) for i in range(5)]
    expr='+'.join('eq(n\\,'+str(t)+')' for t in ticks)
    cmd=['ffmpeg','-threads','2','-v','error','-ss',str(start/fps),'-i',str(media),'-an','-vf',f'select={expr},scale=320:180','-fps_mode','passthrough','-frames:v','5','-f','rawvideo','-pix_fmt','rgb24','-']
    data=subprocess.check_output(cmd)
    out=Image.new('RGB',(1600,390),'#101b25')
    pen=ImageDraw.Draw(out)
    track=reftrack(ref)
    for i,t in enumerate(ticks):
        size=320*180*3
        if (i+1)*size<=len(data):out.paste(Image.frombytes('RGB',(320,180),data[i*size:(i+1)*size]),(i*320,0))
        pen.text((320*i+4,184),f'{stem}  F{start+t}',fill='white')
        bodies=track[t]
        valid=[p for b in bodies for p in b if p]
        if not valid:continue
        x,y=zip(*valid);s=min(290/max(1,max(x)-min(x)),160/max(1,max(y)-min(y)))
        def xy(p):return ((p[0]-min(x))*s+i*320+10,(p[1]-min(y))*s+210)
        for j,body in enumerate(bodies):
            for a,b in EDGES:
                if body[a] and body[b]:pen.line([xy(body[a]),xy(body[b])],fill=['#bafa72','#69caff','#ffa875'][j%3],width=3)
    out.save(path,quality=94)
if __name__=='__main__':
    extract()
    groups=sys.argv[1:]
    if groups:
        refs={clip['ref'] for g in groups for clip in runpy.run_path(str(HERE/'groups'/f'{g}.py'))['CLIPS'].values()}
    else:refs={r['ref'] for r in json.loads((OUT/'list.json').read_text())}
    for ref in sorted(refs):
        print(ref,save(ref),flush=True)
        if groups:proof(ref)
