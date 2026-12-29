"""Publish only editor assets whose recorded transforms were rechecked after reopening."""
from pathlib import Path
import json,sys,shutil,re,collections
ROOT=Path(__file__).resolve().parents[3]
OUT=ROOT/'AnimationLibrary/hand'
project=Path(sys.argv[1]).resolve()
source=project/'Content/AnimationLibrary/Handmade'
target=ROOT/'Unreal/Rushyard/Content/AnimationLibrary/Handmade'
log=Path(sys.argv[2]).read_text(errors='replace')
records={(k,int(n)) for k,n in re.findall(r'HandKey checked (HK_\w+) (\d+)',log)}
data=json.loads((OUT/'list.json').read_text())
names={(key,m['frames']) for m in data for key in m['files']}
assert len(data)==582 and names==records
assert all(m.get('review') and m['review'][0] in ('reference','variation','staged','revise') for m in data)
assert all((source/(key+'.uasset')).is_file() for key,n in names)
target.mkdir(parents=True,exist_ok=True)
for key,n in names:
    shutil.copy2(source/(key+'.uasset'),target/(key+'.uasset'))
counts=collections.Counter(r['review'][0] for r in data)
rows=['# Breakaway · Hand-keyed animation list','',
 f"{len(data)} actions · {len(names)} player sequences · {sum(r['handKeys'] for r in data):,} keyed poses · 60 frames per second",'',
 '[Open the motion viewer](index.html) · [Open the spreadsheet data](motions.csv) · [Inspect matched frame samples](by-frame.csv)','',
 'The review labels describe the relationship between the action and its film reference. A reference label means the main action appears on film. Variations change the approach, participants or result. Staged actions borrow only a related movement. A revision flag marks a remaining defect. These labels describe visual review and do not certify frame accuracy.','',
 ' · '.join(f"{count} {key}" for key,count in counts.items()),'']
for category in dict.fromkeys(m['category'] for m in data):
    clips=[m for m in data if m['category']==category]
    rows += [f'## {category} ({len(clips)})','', '| ID | Action | Players | Key poses | Seconds | Footage and frames | Review |','|---|---|---:|---:|---:|---|---|']
    for m in clips:
        rows.append(f"| [{m['id']}](index.html#{m['id']}) | {m['name']} | {m['actors']} | {m['handKeys']} | {(m['frames']-1)/60:.2f} | {m['ref']} | {m['review'][0]} |")
    rows+=['']
(OUT/'Motions.md').write_text('\n'.join(rows))
print(rows[2],counts)
