"""Run after sourcing tools/field/env.sh with "$py" tools/field/test_live_tackles.py."""
import numpy as np

from field import engine
from single import Single, HEADER, WIDTH, leverage
from test_coverage_pressure import poses


def test_single_pair():
    normal = np.array([1., 0.])
    square, edge = [1., 0., -9., 0.], [1., 7., 0., 6.]
    for vel in (square, edge):
        v = np.array(vel).reshape(2, 2)
        assert leverage(v, normal, -6) < leverage(v, normal, 6)
    sim = Single(engine(False), match=True)

    def resolve(velocity, rating, help_impulse=None):
        packet = np.zeros(HEADER + 4 * WIDTH, dtype='<f4')
        packet[0], packet[3], packet[8], packet[9] = 3, 1, 1/60, 1
        packet[4:8] = velocity
        packet[12] = 256 | ((64 + rating) << 17)
        packet[HEADER:] = poses(.45, .30).ravel()
        # Reproduce the game gate at 60 Hz with the CPU contact policy.
        # Keep the original pose as an upright, blocked stride target.
        blend = 0
        for tick in range(1, 201):
            if help_impulse and tick == 11:
                packet[6:8] = help_impulse
                packet[12] = 256 | 16384
            reply = sim.update(packet)
            assert reply[0] == tick and np.isfinite(reply).all()
            assert sim.rating == rating
            if reply[180]:
                return 'down', tick
            blend = blend + 1 if reply[182] >= 19 else 0
            if blend >= 17:
                assert not sim.grips
                # Send a real handoff before reusing the same solver, so
                # the subsequent test also checks stale resume state.
                packet[:3] = 4, tick + 1, 1
                sim.update(packet)
                return 'escaped', tick
            packet[:2] = 4, tick + 1
            packet[12] = 256
        raise AssertionError('unresolved contact')

    brush = resolve(edge, 12)
    square_hit = resolve(square, -12)
    stalled = resolve([.2, 0., -.4, 0.], 20)
    alone = resolve([4., 0., -6., 0.], 12)
    assisted = resolve([4., 0., -6., 0.], 12, [-3., 0.])
    assert brush[0] == 'escaped' and square_hit[0] == 'down'
    assert stalled[0] == 'escaped' and stalled[1] > brush[1]
    assert alone[0] == 'escaped' and assisted[0] == 'down'
    print('brush', brush, 'square', square_hit, 'stalled', stalled,
          'alone', alone, 'assisted', assisted)


if __name__ == '__main__':
    test_single_pair()
