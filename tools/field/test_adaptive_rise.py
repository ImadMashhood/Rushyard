"""Run with the Windows SOMA runtime or the normal field environment."""
import numpy as np
from field import engine
from recovery import RecoveryPool
from contact import WIDTH
from test_coverage_pressure import poses


def test_adaptive_rise():
    pool = RecoveryPool(engine(False), 2)
    rows = np.zeros((2, 7+2*WIDTH), dtype='<f4')
    rows[:,0] = 6
    rows[:,1] = [2, 11]
    rows[:,2] = 2
    rows[:,3] = 4.
    rows[:,5] = 1/60
    rows[:,6] = 26
    rows[:,7:] = poses(1.,1.)[:,0].ravel()
    for step in range(110):
        result = pool.batch(rows)
        rows[:,2] = 0
        if min(result[:,3]) >= 18 and step%2==1:
            break
    assert min(result[:,3]) >= 18
    before = result[:,5].copy()
    body = pool.active[2]
    # One body remains on the normal policy. The other fades to the
    # procedural motor without dropping a single integration step.
    rows[0,6] = -1
    for _ in range(12):
        result = pool.batch(rows)
        assert result[0,5] == before[0] and np.isfinite(result).all()
    assert body.light_ticks == 6 and result[1,5] == before[1]+6
    rows[0,6] = 26
    # Approaching opponent on a tick that would normally skip inference.
    last = result[0].copy()
    assert int(last[1])%2 == 0
    result = pool.batch(rows)
    assert result[0,1] == last[1]+1 and result[0,5] == last[5]+1
    assert body is pool.active[2] and body.light_ticks == 0
    assert np.linalg.norm(result[0,6:9]-last[6:9]) < .25
    # Once awake, a second pad impact must apply even on an odd phase.
    before_hit = pool.batch(rows)[0].copy()
    rows[0,3:5] = (2.5, 0.)
    rows[0,6] = -2
    impact = pool.batch(rows)[0]
    assert impact[5] == before_hit[5]+1 and impact[3] == before_hit[3]+1
    assert body.rise_hit and body.d.qvel[0] > .25
    # Reuse a slot after an interrupted get-up.
    rows[0,6] = -1
    pool.batch(rows)
    rows[0,2], rows[0,6] = 2, 26
    result = pool.batch(rows)
    assert result[0,1] == 1 and body.light_ticks == 0
    print('PASS mixed rise, odd-step wake, continuous hips and slot reuse')


def test_full_getup():
    """Compare continuous control, a clear rise and a mid-rise collision."""
    pool = RecoveryPool(engine(False), 3)
    for speed in (1., 4., 7.):
        rows = np.zeros((3, 7+2*WIDTH), dtype='<f4')
        rows[:,0] = 6
        rows[:,1] = [0, 1, 2]
        rows[:,2] = 2
        rows[:,3] = speed
        rows[:,5] = 1/60
        rows[:,6] = 26
        rows[:,7:] = poses(1.,1.)[:,0].ravel()
        finished = {}
        while len(rows):
            result = pool.batch(rows)
            assert np.isfinite(result).all()
            for row, state in zip(rows, result):
                actor = int(row[1])
                row[2] = 0
                if state[4]:
                    assert state[8] > .78 and state[3] < 150
                    finished[actor] = (state[1], state[5])
                if actor == 0 or state[3] < 18:
                    continue
                if actor == 1 or state[3] < 53:
                    row[6] = -1
                elif state[3] == 53:
                    row[6] = -2
                    row[3:5] = [-2.6, 1.]
                else:
                    row[6] = 26
            rows = rows[result[:,4] == 0]
        assert finished[0][0] == finished[1][0] == finished[2][0]
        assert finished[1][1] < finished[2][1] < finished[0][1]
        print('PASS speed', speed, 'full, light and interrupted', finished)


def test_background():
    pool = RecoveryPool(engine(False), 2)
    for native in [pool.native, None] if pool.native else [None]:
        pool.native = native
        rows = np.zeros((2,7+2*WIDTH), dtype='<f4')
        rows[:,:7] = [[6, 0, 2, 4., 0., 1/60, 26], [6, 1, 2, 4., 0., 1/60, 26]]
        rows[:,7:] = poses(1.,1.)[:,0].ravel()
        result = pool.batch(rows)
        rows[:,2] = 0
        rows[0,6] = -3
        for step in range(2,10):
            result = pool.batch(rows)
            assert np.array_equal(result[0,1:], result[1,1:])
        body = pool.active[0]
        old = result.copy()
        for _ in range(7):
            result = pool.batch(rows)
        assert body.light_ticks == 6 and result[0,5] == old[0,5]
        assert result[1,5] == old[1,5]+4 and not result[0,3]
        rows[0,6] = -2
        rows[0,3:5] = (2.,-.5)
        result = pool.batch(rows)
        assert body is pool.active[0] and body.rise_hit and body.light_ticks==0
        assert result[0,5] == old[0,5]+1 and result[0,1]==17
        rows[0,6] = 26
        rows[1,6] = -3
        calls = result[1,5]
        for _ in range(310):
            result = pool.batch(rows)
            assert np.isfinite(result).all()
            for row, state in zip(rows,result):
                if row[1]==1:
                    assert state[5]==calls
                if state[4]:
                    assert state[3] < 150 and state[8] > .78
            rows = rows[result[:,4]==0]
            if not len(rows):
                break
        assert not pool.active
        print('PASS early background, body reuse, impact and finish. Native',bool(native))


if __name__ == '__main__':
    test_adaptive_rise()
    test_full_getup()
    test_background()
