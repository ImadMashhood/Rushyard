"""Offline bank checks, plus optional checks against a MatchTick SoundAudit log."""
from pathlib import Path
from scipy.io import wavfile
import numpy as np
import sys,re
root=Path(__file__).resolve().parents[2]
bank=root/'art/Sound/Bank'
assets=root/'Unreal/Rushyard/Content/Yard/PlayAudio'
groups=dict(Step=5,Land=5,Clash=5,Skip=5,Catch=5,Groan=2,Whistle=3,Call=5,Effort=7,Crush=3,Cut=3,Snap=3,Throw=3,Tip=3,Rush=3)
names=set('Stands Surge Score Cheer Rise Horn Boot Slam Line Twin Mesh Facemask Spiral Gear Laces Break Pulse Race Salute Tick Choose Lock Back Deny Page'.split())
names.update(k+str(i) for k,v in groups.items() for i in range(v))
assert names=={p.stem for p in bank.glob('*.wav')}
for key in sorted(names):
    assert (assets/(key+'.uasset')).is_file(),key
    rate,x=wavfile.read(bank/(key+'.wav'))
    assert rate==48000 and x.dtype==np.int16 and len(x)>500,key
    assert 1000<abs(x.astype(float)).max()<32767,key
    if key in ('Stands','Surge'):
        assert x.ndim==2
        assert np.max(abs(x[0].astype(float)-x[-1]))<np.percentile(abs(np.diff(x.astype(float),axis=0)),99.99)
print(len(names),'imported 48 kHz cues with both loop boundaries checked')
for arg in sys.argv[1:]:
    path=Path(arg)
    log=(path/'ue.log').read_text()
    assert 'Field mix loaded 85 sounds, ambience 1/1' in log
    assert 'Missing field sound' not in log
    events=[(int(f),name) for f,name in re.findall(r'FieldFX (\d+) (\w+)',log)]
    assert events and all(key in names for _,key in events)
    for group in groups:
        seq=[key for _,key in events if re.fullmatch(group+r'\d',key)]
        if group not in ('Call','Groan','Whistle'):
            assert all(a!=b for a,b in zip(seq,seq[1:])),group
    if 'FullGame play=' in log:
        for prefix in ['Snap','Throw','Catch','Step','Whistle']:
            assert any(key.startswith(prefix) for _,key in events),prefix
        if 'call=5 ' in log:
            assert any(key=='Horn' for _,key in events)
    rate,x=wavfile.read(path/'RushyardMix.wav')
    x=x.astype(float)/32768
    assert rate==48000 and x.ndim==2
    assert abs(x).max()>.05 and np.mean(abs(x)>.9999)<.00001
    print(path.name,len(events),'events',round(len(x)/rate,3),'seconds, peak',round(20*np.log10(abs(x).max()),2),'dBFS')
