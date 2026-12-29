"""Replay identical mixed contacts through parallel and scalar recovery."""
import numpy as np
import recovery
from contact import WIDTH, predict_group
from test_coverage_pressure import poses


class Motor:
    def __init__(self):
        self.history = []

    def run(self, keys, obs):
        self.history.append(obs)
        return [np.zeros((len(obs['current_ground_heights']), 52), np.float32)]


def check():
    new, ref = recovery.RecoveryPool(Motor(), 3), recovery.RecoveryPool(Motor(), 3)
    ref.native = None
    batch = np.zeros((3, 7+2*WIDTH), dtype='<f4')
    batch[:, 0] = 6
    batch[:, 1] = [10, 2, 15]
    batch[:, 3] = [5., 2., 1.]
    batch[:, 5] = 1/60
    batch[:, 6] = [50, 42, 56]
    batch[:, 7:] = poses(1., 1.)[:, 0].ravel()
    batch[:, 2] = [1, 2, 3]
    fast = recovery.predict_solo
    peak_rise = np.zeros(3)
    for tick in range(165):
        actual = new.batch(batch)
        peak_rise = np.maximum(peak_rise, actual[:, 3])
        try:
            recovery.predict_solo = predict_group
            expected = ref.batch(batch)
        finally:
            recovery.predict_solo = fast
        np.testing.assert_allclose(actual, expected, atol=2e-5)
        assert len(new.net.history) == len(ref.net.history)
        if new.net.history:
            live, scalar = new.net.history.pop(), ref.net.history.pop()
            for name in scalar:
                np.testing.assert_allclose(live[name], scalar[name], atol=2e-5,err_msg=name)
        batch[:, 2] = 0
    assert (peak_rise > 100).all()
    print('Mixed launch, release, impact and rise matched scalar inputs and poses over 165 ticks. Native:',bool(new.native))


if __name__ == '__main__':
    check()
