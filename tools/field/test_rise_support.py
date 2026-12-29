"""Check the four support choices directly on the game rig, without inference."""
import mujoco as mj
import numpy as np
from scipy.spatial.transform import Rotation as R

from flight import Flight
from rise import Rise


def test_supported_rises():
    sim = Flight(None)
    sim.independent = True
    sim.tick = 1
    for axis, degrees, expected in [
        ('y', 90, 'prone'), ('y', -90, 'back'),
        ('x', 90, 'right'), ('x', -90, 'left')
    ]:
        mj.mj_resetData(sim.m, sim.d)
        sim.d.qpos[2] = .23
        sim.d.qpos[3:7] = R.from_euler(axis, degrees, degrees=True).as_quat(scalar_first=True)
        mj.mj_forward(sim.m, sim.d)
        rise = Rise(sim, 0)
        assert rise.prone == (expected == 'prone')
        assert rise.sideways == (expected in ('left', 'right'))
        goal = np.zeros(52)
        weights = []
        for frame in range(123):
            rise.prepare(sim, goal)
            assert np.isfinite(goal).all() and np.isfinite(rise.target).all()
            weights.append(rise.height)
            if frame == 21 and rise.sideways:
                assert rise.side == (expected == 'right')
                # The same shoulder stays down until weight has transferred.
                assert np.sign(rise.frame.as_matrix()[2, 1]) == np.sign(degrees)
            if frame == 48:
                # One knee is pulled ahead while the other supports the hips.
                assert abs(goal[36+8*rise.side]) > abs(goal[36+8*(1-rise.side)]) + .45
        assert weights[45] < .58 and weights[-1] > .95
        assert rise.frame.as_matrix()[2, 2] > .99


if __name__ == '__main__':
    test_supported_rises()
    print('Prone, supine and both side support paths passed')
