"""Validate recorded frames, grip and separation on the review rig."""
import os,array
import hashlib
import json
import math
from pathlib import Path
from catalog import CATCHES, CURRENT, GESTURES, TOUCHDOWNS, catch_name, comparable

root=Path(os.getenv('FILM_OUTPUT',Path(__file__).resolve().parents[2]/'docs'/'film-room'))
rows=json.loads((root/'index.json').read_text())
assert len({c['id'] for c in rows})==len(rows)
assert {c['id'] for c in rows if c['fmt']=='ue'}==CURRENT
assert all(c['fmt']=='ue' or (c['fmt']=='study' and c['id'].startswith('AB')) for c in rows)
refs=json.loads((root/'sources.json').read_text())
assert len(refs['catch'])==len(refs['mirror'])==len(CATCHES)
assert set(refs['gesture'])=={f'RY{i:03}' for i in GESTURES}
def floats(c):
    data=(root/'clips'/(c['id']+'.bin')).read_bytes()
    assert hashlib.sha256(data).hexdigest().startswith(c['hash'])
    a=array.array('f',data)
    assert all(map(math.isfinite,a))
    if c['fmt']=='study':
        assert len(a)==c['n']*163
        return
    stride=7+c['cast']*364
    assert len(a)==stride*c['n']
    for start in range(0,len(a),stride):
        f=a[start:start+stride]
        yield f[:3],[[f[k:k+3] for k in range(p,p+357,7)] for p in range(7,stride,364)]

def pads(p):
    parts=[(4,4,.174),(0,0,.205),(2,2,.235),(2,3,.223),(2,0,.196)]
    for side in range(2):
        parts.extend([(j+side,k+side,r) for j,k,r in [
            (7,7,.15),(13,15,.144),(15,15,.12),(15,17,.091),(9,9,.096),(9,11,.084)]])
    return [(tuple((u+v)*.5 for u,v in zip(p[i],p[j])),r) for i,j,r in parts]

release=0
distance=[]
for row in rows:
    name=row['id']
    frames=list(floats(row))
    if row['fmt']!='ue':continue
    if row['group']=='Touchdowns':
        action=refs['gesture'][name]['ball']
        assert action in {'Drop','Spike','Toss','Display','Present','Carry'},(name,action)
        left=any(ball[2]<.17 for ball,_ in frames)
        if left:release+=1
        assert left==(action in ('Drop','Spike','Toss')),(name,action)
    if name in ['RY001','RY002','RY003','RY004','RY006','RY007','RY008','RY009','RY010']:
        d=[math.dist(ball,body[0][12]) for ball,body in frames]
        assert min(d)>.08 and max(d)<.25,(name,min(d),max(d))
        distance.extend(d)
    if row['group']=='Contact':
        counts=[0]*4
        for _,cast in frames:
            volumes=list(map(pads,cast))
            for j in range(1,len(cast)):
                hips=math.dist(cast[0][0][:2],cast[j][0][:2])<.73
                overlap=any(math.dist(a,b)<r+s for a,r in volumes[0] for b,s in volumes[j])
                counts[int(hips)*2+int(overlap)]+=1
        print(name,'neither / pads only / planar radius only / both',counts)
assert {r['id'] for r in rows if r['group']=='Touchdowns'}=={f'RY{i:03}' for i in TOUCHDOWNS}
print(len(rows),'clips',sum(c['n'] for c in rows),'frames,',release,'TD releases')
print(len(distance),'carry samples, ball center to wrist in metres',min(distance),max(distance))

# The catalog must keep its raw evidence. Do not report an authored take
# as a separate captured source. Archived recordings use the former stride.
for track in [*refs['take'].values(),*refs['gesture'].values(),*refs['passage']]:
    frames=track['frames']
    assert len(frames)>1 and track['fps']>0 and track['url'].startswith('https://')
    if 'take' in track:assert len(frames)==track['count']
    if 'video' in track and track.get('cleared') and 'sheet' not in track:
        print('Track only · no local film for',track['video'],track['first'])
    if 'sheet' in track:
        assert (root/track['sheet']).stat().st_size>100
        if 'video' in track:
            assert track['cleared'] and track['width']>0 and track['height']>0
    assert all(len(f) in (17,21,26,77) for f in frames)
    assert all(len(p)==3 and all(map(math.isfinite,p)) for f in frames for p in f)
for c in rows:
    if c['id'].startswith('WR'):
        i=CATCHES.index(c['id'])
        assert c['group']=='Catches' and c['name']==catch_name(i)==c['direction']+' · '+c['movement']
        assert 'previous' not in c
        source=refs['passage'][refs['catch'][i]]
        assert source['kind']=='catch'
        assert source.get('effectiveFps',source['fps'])>0
        assert source['first']+source['eventIndex']==source['event']
        assert 0<=source['eventIndex']<len(source['frames'])
        assert c['n']==82 and c['event']==37 and c['outcome'] in ('Secured','Miss')
    if c['id'] in refs['gesture']:
        motion=refs['gesture'][c['id']]
        assert 0<=motion['startAt']<motion['endAt']<c['n'],c['id']
    if c['id']=='RY148' and 'carrier' in refs:
        assert len(refs['carrier'])==c['n']
    if 'previous' in c:
        old=c['previous']
        assert comparable(c,old)
        content=(root/'previous'/'clips'/(c['id']+'.bin')).read_bytes()
        width=4*(7+old['cast']*147)
        assert len(content)==old['n']*width and hashlib.sha256(content).hexdigest().startswith(old['hash'])
print(sum('previous' in c for c in rows),'originals checked')
print(len(CATCHES),'receiver captures from',len(set(refs['catch'])),'distinct source windows')
print(len(refs['gesture']),'expressions and kicks,',sum('sheet' in d for d in refs['gesture'].values()),'with local film')
