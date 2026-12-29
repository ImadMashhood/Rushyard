"""Exercise raised-hip knee contact using the live SOMA controller."""
import numpy as np
from field import engine
from single import Single, HEADER, WIDTH
from test_coverage_pressure import poses


def test_hurdle_recovery():
    sim = Single(engine(False), match=True)
    real_contact = sim.record_contact
    touched = set()

    def contact(a, b, position):
        touched.add(a)
        real_contact(a, b, position)

    sim.record_contact = contact

    def incident(velocity, assist=False):
        touched.clear()
        packet = np.zeros(HEADER + 4 * WIDTH, dtype='<f4')
        packet[0], packet[3], packet[8], packet[9] = 3, 1, 1/60, 1
        packet[4:8] = velocity
        packet[12] = 256 | 32 | (76 << 17)
        # Match the 1.58 m hip height logged on the interrupted hurdle.
        # The underlying animation resumes its stride as soon as the
        # collision starts. Only the solver knows the actual landing.
        p = poses(.45, .29)
        p[:, 0, 2] = 1.58
        p[:, 1, 1] = .2
        packet[HEADER:] = p.ravel()
        blend = 0
        for tick in range(1, 181):
            if assist and tick == 22:
                packet[6:8] = (-4., -4.)
                packet[12] = 256 | 16384
            reply = sim.update(packet)
            assert reply[0] == tick and np.isfinite(reply).all()
            if tick == 1:
                p[:, 0, 2] = 1.02
                packet[HEADER:] = p.ravel()
            if tick == 5 and velocity[1]:
                assert sim.d.xpos[1, 2] > 1.3 and sim.recovering and not sim.steady
            if reply[180]:
                assert touched.intersection((41, 49))
                return 'down', tick
            blend = blend + 1 if reply[182] >= 19 else max(0, blend - 2.125)
            if blend >= 17:
                assert touched.intersection((41, 49))
                assert sim.tick - sim.plant <= 14 and not sim.grips
                assert tick >= 35 and sim.downed[0] == 999
                return 'recovered', tick
            packet[:2] = 4, tick + 1
            packet[12] = 256
        raise AssertionError('hurdle stuck in recovery')

    brush = incident((1, 7, 0, 6))
    assisted = incident((1, 7, 0, 6), True)
    hit = incident((6, 0, -9, 0))
    assert brush[0] == 'recovered' and hit[0] == 'down'
    assert assisted[0] == 'down' or assisted[1] > brush[1]
    print('hurdle', brush, 'with second hit', assisted, 'square contact', hit)


if __name__ == '__main__':
    test_hurdle_recovery()
