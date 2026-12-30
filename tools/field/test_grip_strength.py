"""Compare like-for-like spring loads after real rated tackle entry."""
import numpy as np
from field import engine
from single import Single, HEADER, WIDTH
from test_coverage_pressure import poses


def test_strength():
    sim = Single(engine(False), match=True)

    def tension(strength, gap=.09, drive=False):
        packet = np.zeros(HEADER + 4 * WIDTH, dtype='<f4')
        packet[0], packet[3], packet[8] = 3, 1, 1/60
        packet[9] = 2 + (strength << 6) + (int(drive) << 13)
        packet[12] = 256 | (64 << 17)
        packet[4:8] = (4, 0, -6, 0)
        packet[HEADER:] = poses(.45, .30).ravel()
        reply = sim.update(packet)
        assert reply[0] == 1 and np.isfinite(reply).all()
        assert sim.equipment.missing == 0 and sim.grips
        # Pull the same one-handed grip a known distance. Measure the
        # actual force applied at the root, independent of the fall.
        d = sim.d
        d.cvel[:] = 0
        sim.wrap_until = 0
        sim.advantage = 0.
        sim.landing = None
        offset = d.xpos[1] + np.array([gap, 0., 0.]) - d.xpos[80]
        sim.grips = {0: (1, 80, np.zeros(3), d.xmat[80].reshape(3,3).T @ offset)}
        sim.grip()
        assert np.allclose(d.qfrc_applied[:3], -d.qfrc_applied[58:61])
        return np.linalg.norm(d.qfrc_applied[:3])

    loads = [tension(s) for s in (68, 80, 100)]
    assert 0 < loads[0] < loads[1] < loads[2]
    assert tension(80, drive=True) > loads[1]
    assert tension(68, .17) == 0 < tension(100, .17)
    print('Weak, average and strong grip at 9 cm (N)', np.round(loads, 2))


if __name__ == '__main__':
    test_strength()
