"""Probe the actual live solver with a pitched defender and varying offsets."""
import numpy as np
from scipy.spatial.transform import Rotation
from field import engine
from single import Single, HEADER, WIDTH
from test_coverage_pressure import poses


def test_dive_wrap():
    sim = Single(engine(False), match=True)
    for side in (0., .12, .24, .36, .6, 1.2):
        packet = np.zeros(HEADER + 4*WIDTH, dtype='<f4')
        packet[0], packet[3], packet[8], packet[9] = 3, 1, 1/60, 1
        packet[12] = 256 | 2 | (64 << 17)
        packet[4:8] = (3, 0, -6, 0)
        entry = poses(.91, .68)
        entry[:, 1, 1] = side
        pitch = Rotation.from_euler("ZY", [np.pi, 1.1])
        entry[:, 1, 3:].reshape(2, 21, 4)[:] = pitch.as_quat()
        packet[HEADER:] = entry.ravel()
        for i in range(30):
            out = sim.update(packet)
            assert np.isfinite(out).all()
            if out[0] < 0:
                break
            packet[:2] = 4, i+2
            packet[12] = 256
        if side > .5:
            assert out[0] == -1
        else:
            assert out[0] == 30 and sim.wrap_until and sim.grip_steps > 30
            if side == 0:
                assert sim.downed[0] < 30
        print('offset', side, 'grip substeps', sim.grip_steps if out[0] >= 0 else 0)


if __name__ == '__main__':
    test_dive_wrap()
