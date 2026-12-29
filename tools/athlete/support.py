"""Check stance support separately from the existing floor-penetration check."""
from pathlib import Path
import sys,json,math

def read(path):
    states={}
    support={}
    for line in Path(path).read_text(errors='replace').splitlines():
        if 'LabState,' in line:
            d,f,phase,*_=map(int,line.split('LabState,')[1].split(','))
            states[d,f]=phase
        if 'LoadFoot,' in line:
            d,f,i,z=map(float,line.split('LoadFoot,')[1].split(','))
            if (d,f,i) in support or not math.isfinite(z):
                raise ValueError(line)
            support[d,f,i]=z
    assert len(states)==2574 and len(support)>350
    return {k:z for k,z in support.items() if states[k[:2]]==1}

live=read(sys.argv[1])
if len(sys.argv)>2:assert read(sys.argv[2])==live
assert {6,12,13,14,15,17,18}<={d for d,f,i in live}
assert min(live.values())>=-.001 and max(live.values())<1.0
result=dict(live_contact_player_steps=len(live),lowest_cm=min(live.values()),highest_cm=max(live.values()),
            scope='Minimum of the four cleat probes per upright player on pads or in a wrap during live play. Excludes hurdle, vault and fall. Does not measure lateral slip.')
print(result)
Path('art/Athlete/FootSupport.json').write_text(json.dumps(result,indent=2)+'\n')
