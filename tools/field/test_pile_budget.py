"""Fixed three-body impact plus thirteen simultaneous independent falls.
These timings exclude rendering/IPC. Early launches are identical in both runs.
"""
from time import perf_counter
import numpy as np
from concurrent.futures import ThreadPoolExecutor
from contact import Pair, paired_step
from field import engine
from recovery import RecoveryPool
from test_settled_recovery import launch
from test_triple import impact
from triple import Triple


def replay(pair,pool,enabled,executor):
    times = []
    combined = 0
    pair.recoveries = pool
    primary = []
    for _ in range(3):
        q = impact()
        rows = launch(13)
        for tick in range(180):
            start = perf_counter()
            if enabled and len(rows) and tick and all(s.landing.active[0] for s in pool.active.values()):
                request = np.concatenate(([9],q,[7],rows.ravel()),dtype='<f4')
                replies = []
                hit = paired_step(pair,request.tobytes(),executor,replies.append)
                assert len(replies) == 2 and replies[0] == hit.tobytes()
                result = np.frombuffer(replies[1],dtype='<f4').reshape(len(rows),93)
                combined += 1
            else:
                hit = pair.packet(q.tobytes())
                if len(rows):
                    result = pool.batch(rows)
            times.append((perf_counter()-start)*1000)
            assert np.isfinite(hit).all() and hit[0] == tick+1
            primary.append(hit.copy())
            q[:2] = 4,tick+2
            if len(rows):
                rows = rows[result[:,4]==0]
                rows[:,2] = 0
                # Budget of four with three active tacklers. Keep slot 0
                # physical. Assume the other 12 have cleared gameplay checks.
                if enabled:
                    rows[(rows[:,1]!=0) & (result[result[:,4]==0,3]>=14),6] = -4
        assert not pool.active
    a = np.array(times).reshape(3,180)
    for name,values in [('all',a),('initial',a[:,:60]),('rise',a[:,60:])]:
        print(enabled,name,'mean p95 p99 ms, missed ticks',
              np.round([values.mean(),*np.percentile(values,[95,99])],2),
              np.sum(values>1000/60), '/', values.size)
    if enabled:
        assert combined > 0
    return np.stack(primary)


if __name__ == '__main__':
    net = engine(False)
    pair = Pair(net)
    pair.triple = Triple(net)
    pair.triple.warm()
    pool = RecoveryPool(net,13)
    with ThreadPoolExecutor(max_workers=1) as executor:
        full = replay(pair,pool,False,executor)
        adaptive = replay(pair,pool,True,executor)
    np.testing.assert_allclose(full,adaptive,atol=1e-5,rtol=0.)
    print('PASS primary trajectory')
