"""Swept coverage entry tests using the same padded MuJoCo model as practice."""
import numpy as np
from single import Single, WIDTH, HEADER


def poses(before, after, lateral=0.):
    p = np.zeros((2, 2, WIDTH))
    p[:, :, 2] = 1.02
    p[:, :, 6::4] = 1.
    p[:, 1, 6::4] = 0.
    p[:, 1, 5::4] = 1.
    p[:, 1, 0] = (before, after)
    p[1, :, 1] = lateral
    return p


def entry_tick(sim, limit, start, end, lateral=0.):
    p = poses(start, end, lateral)
    sim.pressure_limit, sim.load, sim.peak = limit, 0., 0.
    for tick in range(1, 13):
        velocity = (p[1, :, :2]-p[0, :, :2])*60
        if sim.probe(p, velocity, 1/60):
            return tick
        p[0] = p[1]
    return None


def check():
    sim = Single(None, match=True)
    # A grazing contact at a shared 9 m/s is still a grazing contact.
    assert entry_tick(sim, 1., .36, .356, .15) is None
    assert entry_tick(sim, 1., .35, .35) is None
    assert entry_tick(sim, 1., .45, .35) == 1
    # Unchanged tackling path after possession.
    assert entry_tick(sim, 0., .36, .356) == 1
    ticks = [entry_tick(sim, t, .336, .336) for t in (.8, 1., 1.2)]
    assert 1 < ticks[0] < ticks[1] < ticks[2]
    # Round-trip a rejected sweep using the extended wire format.
    def probe(gap, previous):
        packet = np.zeros(HEADER + 4*WIDTH + 2, dtype='<f4')
        packet[0], packet[8], packet[9], packet[12] = 3, 1/60, 1, 256 | 512 | 1024
        packet[HEADER:-2] = poses(gap, gap).ravel()
        packet[-2:] = 1., previous
        reply = sim.update(packet)
        assert reply.shape == (185,) and reply[0] == -1
        return reply[180]
    first = probe(.336, 0.)
    second = probe(.336, first)
    assert 0 < first < second
    assert probe(.65, second) == 0.
    assert probe(.336, 0.) == first
    print('Coverage brush, hard hit, tackle, reset and sustained pressure passed. Entry ticks:', ticks)


if __name__ == '__main__':
    check()
