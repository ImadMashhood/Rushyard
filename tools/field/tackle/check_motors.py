"""Replay two captured UE starts and stress-test the trained landing motors."""
import json
import numpy as np
from defender import Defender, ROOT, RELEASE
from field import engine
from single import Single

def replay(s,lane,active,speed=5.4):
    cmd=np.load(ROOT/f'Training/references/tackle/entries/{lane}.npy')
    poses=cmd[13:].reshape(2,2,87)
    # Synthetic velocity sweep. Keep the input poses constant.
    s.active_landing=active
    assert s.probe(poses,cmd[4:8].reshape(2,2)*speed/5.4,cmd[8])
    assert not s.disabled.any() and not s.grips
    distances=[]
    held=[]
    for tick in range(105):
        s.step_live(poses[1],False)
        assert np.isfinite(s.d.qvel).all() and np.isfinite(s.d.ctrl).all()
        # Sample the settled grade before stand-up restores motor strength.
        if active:
            for i in np.flatnonzero(s.downed+12==tick):
                sl=slice(i*52,(i+1)*52)
                np.testing.assert_allclose(s.m.actuator_gainprm[sl,0],s.gain[sl,0]*s.landing.strength[i])
        if s.grips:held.append(tick)
        distances.append(np.linalg.norm(s.d.xpos[27]-s.d.xpos[10]))
    assert not s.grips
    assert max(s.downed)<100
    tone=s.landing.strength if active else np.full(2,.055)
    if active:
        assert np.all((tone>=.04)&(tone<=.8))
        assert np.all(s.disabled==(tone<=.05))
        assert np.all(s.calls[~s.disabled]==53)
    return dict(lane=lane,active=active,entrySpeed=speed,down=s.downed.tolist(),
                lastGrip=max(held,default=None),calls=s.calls.tolist(),
                tone=tone.round(3).tolist(),wristChestM=round(float(np.mean(distances[-20:])),3))

if __name__=='__main__':
    sim=Single(engine(True))
    sim.defender=Defender()
    report=[]
    for lane in (-.25,.32):
        before,after=(replay(sim,lane,mode) for mode in (False,True))
        assert after['lastGrip'] >= max(after['down'])
        assert after['wristChestM'] < before['wristChestM']
        report.extend([before,after])
    sweep=[replay(sim,.14,True,speed) for speed in (5.4,7.5,9.,10.5,13.)]
    assert np.all(np.diff([row['tone'] for row in sweep],axis=0)<=0)
    assert min(sweep[-1]['tone'])<=.05
    report.extend(sweep)
    for row in report:print(row)
    (RELEASE/'ground-motors.json').write_text(json.dumps(report,indent=2)+'\n')
