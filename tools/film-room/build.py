"""Publish only recorded animation data, static viewer, licensed fonts and registry."""
import os,array,base64,hashlib,json,math,pathlib,shutil,subprocess,sys
from tempfile import TemporaryDirectory
from catalog import BOOK, CATCHES, CONTROLLED, CURRENT, DIRECTIONS, FINISHES, GESTURES, TOUCHDOWNS, catch_name, comparable
P=pathlib.Path
here=P(__file__).resolve().parent
root=here.parents[1]
docs=root/'docs'
dist=P(os.getenv('FILM_OUTPUT',docs/'film-room'))
data=dist/'clips'
data.mkdir(exist_ok=True,parents=True)
manifest=[]
index=dist/'index.json'
def publish(path,content):
    # A tab reading during a rebuild should see a complete file or its
    # predecessor, never a partial frame or a truncated catalog.
    with TemporaryDirectory(dir=path.parent) as tmp:
        staged=P(tmp)/path.name
        staged.write_bytes(content)
        staged.replace(path)
stale=json.loads(index.read_text()) if index.exists() else []
if len(sys.argv)!=6:
    raise SystemExit('Give the controlled, seven, eight, book and receivers Saved/Film folders.')
gestures=json.loads((root/'art/MotionLab/Expressions.json').read_text())
if set(gestures)!={f'RY{i:03}' for i in GESTURES}:
    raise SystemExit('Regenerate the 41 gestures and six kicks before publishing Film Room.')
receiver=json.loads((root/'art/MotionLab/ReceiverFilm.json').read_text())
if len(receiver.get('source',[]))!=24 or len(receiver.get('mirrored',[]))!=24:
    raise SystemExit('Regenerate the 24 receiver references before publishing Film Room.')
for directory,expected in zip(map(P,sys.argv[1:]),([i-1 for i in CONTROLLED],[900],[900],BOOK,range(1000,1024))):
    missing=[i for i in expected if not (directory/f'{i:03}.bin').is_file()]
    if missing:
        raise SystemExit(f'Incomplete review under {directory}. Missing recordings {missing}')
def add(key,group,name,body,cast=1,fmt='ue',event=None):
    stride={'ue':4*(7+364*cast),'study':652}[fmt]
    assert len(body)%stride==0 and len(body)>=stride*2,key
    a=array.array('f',body)
    assert all(map(math.isfinite,a)),key
    publish(data/(key+'.bin'),body)
    manifest.append(dict(id=key,group=group,name=name,n=len(body)//stride,cast=cast,fmt=fmt,event=event,hash=hashlib.sha256(body).hexdigest()[:10]))
def from_doc(doc,name):
    return json.loads((docs/doc).read_text().split('const '+name+'=',1)[1].split(';',1)[0])
# Engine capture and hands-on packaged match checks save to isolated profiles.
film=P(sys.argv[1])
for number in CONTROLLED:
    i=number-1
    key=f'RY{number:03}'
    group,label,count=(film/f'{i:03}.txt').read_text().split('\t')
    body=(film/f'{i:03}.bin').read_bytes()
    if number in TOUCHDOWNS:
        label+=' · '+gestures[key]['ball']
    add(key,group,label,body,int(count))
for width,path in zip([7,8],sys.argv[2:]):
    tape=(P(path)/'900.bin').read_bytes()
    for j,(title,start,stop,actors) in enumerate([('Snap to release',0,104,[0]),('Route and coverage',28,182,[1,2]),('Full passing play',0,182,[0,1,2])]):
        reel=bytearray()
        for n in range(start,stop):
            k=n*(7+3*364)*4
            reel+=tape[k:k+28]
            for slot in actors:
                offset=k+28+1456*slot
                reel+=tape[offset:offset+1456]
        add(f'GM{width}{j+1}','Game film',f'{width}v{width} · {title}',reel,len(actors))
book=P(sys.argv[4])
for i in BOOK:
    group,label,count=(book/f'{i}.txt').read_text().split('\t')
    add(f'PB{i}',group,label,(book/f'{i}.bin').read_bytes(),int(count))
subprocess.run(['node',root/'tools/motion/posebench/mesh.mjs',dist/'mesh.js','--hands'],check=True,cwd=root)
rig=json.loads((dist/'mesh.js').read_text().split('=',1)[1].rstrip(';\n'))
assert len(rig['bind'])==51
rig['ball']=base64.b64encode((root/'Unreal/Rushyard/Content/Data/ball.bin').read_bytes()).decode()
(dist/'mesh.js').unlink()
publish(dist/'rig.json',json.dumps(rig).encode())
for i,key in enumerate(CATCHES):
    take=P(sys.argv[5])/str(1000+i)
    add(key,'Catches',catch_name(i),take.with_suffix('.bin').read_bytes(),event=37)
    manifest[-1].update(direction=DIRECTIONS[i//3],movement=FINISHES[i%3])
    manifest[-1]['outcome']=take.with_suffix('.txt').read_text().split('\t')[1]
    assert manifest[-1]['n']==82 and manifest[-1]['outcome'] in ('Secured','Miss'),key
assert {c['id'] for c in manifest}==CURRENT
for i,row in enumerate(from_doc('animation-lab.html','trials')):
    for j,take in enumerate(row):
        label=['Sprint stop','180° turn','Moving throw','Over shoulder','High catch','Glancing contact'][i]+' · '+['Baseline','Kimodo','Revised IK','Hybrid','Live'][j]
        add(f'AB{i+1}{j+1}','Motion studies',label,base64.b64decode(take['frames']),fmt='study',event=take['event'])
assert len(set(c['id'] for c in manifest))==len(manifest)
# Keep the original 21-bone exports for direct regression comparisons.
# Rebuilds may reuse the frozen snapshot shipped with the viewer.
baseline=P(os.getenv('RY_BASELINE',docs/'film-room'/'previous'))
if (baseline/'index.json').exists():
    previous=dist/'previous'
    (previous/'clips').mkdir(exist_ok=True,parents=True)
    old={item['id']:item for item in json.loads((baseline/'index.json').read_text()) if item['fmt']!='study'}
    for row in manifest:
        key=row['id']
        if not comparable(row, old.get(key)):continue
        src=baseline/'clips'/(key+'.bin')
        dst=previous/'clips'/src.name
        assert hashlib.sha256(src.read_bytes()).hexdigest().startswith(old[key]['hash'])
        if src.resolve()!=dst.resolve():shutil.copy(src,dst)
        row['previous']=dict(old[key],fmt='old',archived=True)
    if previous.resolve()!=baseline.resolve():
        (previous/'index.json').write_text(json.dumps([old[c['id']] for c in manifest if 'previous' in c]))
subprocess.run([sys.executable,here/'references.py',dist,film],check=True)
publish(index,json.dumps(manifest).encode())
# Retire only known generated exports whose hashes still match the former
# catalog. Keep hand-edited files and the original snapshot untouched.
active={c['id'] for c in manifest}
for old in stale:
    key=old['id']
    if key in active or not key.isalnum() or not old.get('hash'):continue
    path=data/(key+'.bin')
    if path.is_file() and hashlib.sha256(path.read_bytes()).hexdigest().startswith(old['hash']):
        path.unlink()
registry=(docs/'motion-registry.html').read_text()
registry=registry.replace('<title>','<link rel="icon" href="data:,"><title>')
for face in ('Anton','Barlow'):
    registry=registry.replace('../Unreal/Rushyard/Content/Data/'+face+'.ttf',face.lower()+'.woff2')
registry=registry[:registry.index('<nav>')]+'<nav><a href="./">Film room</a>'+registry[registry.index('</nav>'):]
registry=registry[:registry.index(' if(m.source){')]+''' if(m.source)$('meta').textContent=m.source+' / '+m.symbol;
'''+registry[registry.index('}\nfunction draw()'):]
(dist/'registry.html').write_text(registry)
publish(dist/'room.css',(here/'room.css').read_bytes())
for font,weight in [('anton',400),('barlow',600)]:
    where=root/'node_modules/@fontsource'/font
    shutil.copy(where/'files'/f'{font}-latin-{weight}-normal.woff2',dist/(font+'.woff2'))
    shutil.copy(where/'LICENSE',dist/(font+'-license.txt'))
shutil.copy(root/'node_modules/three/LICENSE',dist/'three-license.txt')
publish(dist/'room.js',subprocess.check_output([root/'node_modules/.bin/esbuild',here/'room.js','--bundle','--minify']))
template=(here/'index.html').read_text()
files={name:hashlib.sha256((dist/name).read_bytes()).hexdigest()[:16]
       for name in ('room.js','room.css','index.json','rig.json','sources.json')}
revision=hashlib.sha256((template+json.dumps(files)).encode()).hexdigest()[:16]
publish(dist/'index.html',template.replace('__REVISION__',revision).encode())
# Open tabs check this small marker after all the new assets are in place.
publish(dist/'revision.json',json.dumps(dict(revision=revision,files=files)).encode())
print(len(manifest),'clips,',sum(row['n'] for row in manifest),'frames')
