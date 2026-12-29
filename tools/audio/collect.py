"""Fetch just the CC0 foley and callouts used by mix.py from an immutable kit index."""
from concurrent.futures import ThreadPoolExecutor
import hashlib, json, re, urllib.request
from pathlib import Path
source=Path(__file__).resolve().parents[2]/"art/Sound/Source"
base="https://raw.githubusercontent.com/Mcamento8/open-game-sfx-index/34bbe8b525b5ceff3804915ea745532af11f6055/"
wanted={
    "impact-sounds":r"(footstep_grass|impactSoft_heavy|impactPunch_heavy|impactPlate_light|impactWood_light|impactGeneric_light)_00[0-4]",
    "interface-sounds":r"(click|switch|back|confirmation|select|error|tick|toggle|scroll|close)_001",
    "oga-battle":r"battle_sound_effects/swish_[234]",
    "rpg-audio":r"cloth[123]|beltHandle1|dropLeather|handleSmallLeather|metalClick",
    "voiceover-pack":r"Male/(ready|go|set|war_go_go_go|war_look_out)",
}
def fetch(entry):
    name,path,digest=entry
    p=source/name
    data=p.read_bytes() if p.exists() else urllib.request.urlopen(base+path,timeout=20).read()
    if hashlib.sha256(data).hexdigest()!=digest: raise ValueError(path)
    if not p.exists(): p.write_bytes(data)
if __name__=='__main__':
    source.mkdir(parents=True,exist_ok=True)
    files=[]
    for s in json.load(urllib.request.urlopen(base+"index.json"))["sounds"]:
        if s['pack'] not in wanted or s['license']!='CC0-1.0': continue
        ext='ogg' if s['file_ogg'] else 'wav'
        path=s['file_'+ext]
        if re.fullmatch(wanted[s['pack']],path.split('/',2)[-1][:-4]):
            files.append((Path(path).name,path,s['sha256_'+ext]))
    with ThreadPoolExecutor(6) as pool: list(pool.map(fetch,files))
    (source/'cc0.json').write_text(json.dumps(dict(origin=base,files=files),indent=2)+'\n')
    print(len(files),'files verified')
