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


def test_pursuit_wrap():
    sim = Single(engine(False), match=True)
    # At 60 Hz the closing distances are about 2.5 cm running and 7 cm diving.
    for dive in (False, True):
        for side in (0., .18, .65):
            packet = np.zeros(HEADER + 4*WIDTH, dtype='<f4')
            packet[0], packet[3], packet[8], packet[9] = 3, 1, 1/60, 2 + (80 << 6)
            packet[12] = 256 | (2 if dive else 0) | (64 << 17)
            packet[4:8] = (6, 0, 10 if dive else 7.4, 0)
            entry = poses(-.55, -.48) if dive else poses(-.4, -.375)
            entry[:, 1, 1] = side
            tilt = Rotation.from_euler("Y", .9 if dive else .18)
            entry[:, 1, 3:].reshape(2, 21, 4)[:] = tilt.as_quat()
            packet[HEADER:] = entry.ravel()
            for tick in range(30):
                reply = sim.update(packet)
                assert np.isfinite(reply).all()
                if reply[0] < 0:
                    break
                assert sim.rear_wrap
                packet[:2] = 4, tick+2
                packet[12] = 256
                if not dive and side == 0:
                    # Repeated X inputs during initial contact apply one boost.
                    packet[9] = 2 + (80 << 6) + 8192
                    if tick >= 1:
                        assert np.isclose(sim.squeeze, 1.04 * 1.065)
            if side == .65:
                assert reply[0] == -1 and tick == 0
            else:
                assert reply[0] == 30 and sim.wrap_until >= 19 and sim.grip_steps > 100
    print("Rear grabs, pursuit dives, late X and wide misses passed")


if __name__ == '__main__':
    test_dive_wrap()
    test_pursuit_wrap()
