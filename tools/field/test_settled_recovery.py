"""Stress permits, authority revocation, real re-impact and reused slots."""
import time
import numpy as np
from field import engine
from recovery import RecoveryPool
from test_coverage_pressure import poses


def launch(n):
    rows = np.zeros((n,181), dtype='<f4')
    rows[:,0] = 6
    rows[:,1] = np.arange(n)
    rows[:,2] = 1
    rows[:,3] = np.linspace(1,7,n)
    rows[:,5] = 1/60
    rows[:,6] = 45
    rows[:,7:] = poses(1.,1.)[:,0].ravel()
    return rows


def replay(pool, grant):
    rows = launch(13)
    times, animated, landed = [], set(), set()
    last = {}
    peak = 0.
    for tick in range(320):
        start = time.perf_counter()
        result = pool.batch(rows)
        times.append((time.perf_counter()-start)*1000)
        assert np.isfinite(result).all()
        assert np.array_equal(result[:,0], rows[:,1])
        for state in result:
            i = int(state[0])
            if state[4]:
                assert state[8] > .78
                landed.add(i)
                continue
            body = pool.active[i]
            if body.animated:
                assert grant and state[3] >= 13 and state[2] >= 6
                animated.add(i)
                peak = max(peak, abs(state[8]-last[i][8]))
                assert state[5] == last[i][5]
            last[i] = state
        rows = rows[result[:,4] == 0]
        if not len(rows):
            break
        rows[:,2] = 0
        if grant:
            rows[:,6] = -4
    print('grant',grant,'animated',len(animated),'peak',peak,'mean ms',
          np.mean(times),'ticks 65-144 ms',np.mean(times[65:145]))
    assert len(landed) == 13 and not pool.active
    if grant:
        assert len(animated) >= 10 and peak < .09


def interrupt(pool):
    for event in (45,-2):
        rows = launch(1)
        pool.batch(rows)
        rows[:,2] = 0
        rows[:,6] = -4
        for _ in range(150):
            before = pool.batch(rows)[0]
            body = pool.active[0]
            if body.animated >= 14 and body.phase%2 == 0:
                break
        assert body.animated >= 14
        rows[:,6] = event
        rows[:,3:5] = (2.5,0.)
        after = pool.batch(rows)[0]
        assert pool.active[0] is body and not body.animated
        assert after[5] == before[5]+1 and after[3] == before[3]+1
        assert np.linalg.norm(after[6:9]-before[6:9]) < .15
        assert bool(body.rise_hit) == (event == -2)
        if event == -2:
            assert body.d.qvel[0] > .2
        rows = launch(1)
        state = pool.batch(rows)[0]
        assert state[1] == 1 and not pool.active[0].animated
        print('PASS wake',event)


if __name__ == '__main__':
    pool = RecoveryPool(engine(False),13)
    print('Native recovery',bool(pool.native))
    replay(pool,False)
    replay(pool,True)
    interrupt(pool)
