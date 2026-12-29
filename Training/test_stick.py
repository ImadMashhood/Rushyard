import unittest

import numpy as np
import torch
from stick import CAP, PHASES, SIGMA, Driver, T, command, sticks, targets


class Controls(unittest.TestCase):
    def test_map(self):
        np.testing.assert_allclose(command(0.06, 0.06, 1)[1], 0)
        self.assertAlmostEqual(command(0.0, 1.0, 0.0)[0], -np.pi / 2, places=6)
        self.assertAlmostEqual(command(1.0, 1.0, 0.0)[1], 5.0)
        v = np.linspace(0, CAP, 81)
        np.testing.assert_allclose(command(*sticks(v).T)[:, 1], v, atol=1e-6)

    def test_traces(self):
        for i in range(len(PHASES)):
            c = targets(i)
            self.assertEqual(c.shape, (T, 8, 2))
            self.assertLessEqual(c[:, :, 1].max(), CAP + 1e-5)
            self.assertFalse(np.allclose(c, targets(i, np.random.default_rng(i))))
        self.assertTrue((targets(2)[145, :, 1] == 0).all())
        self.assertTrue((abs(targets(5)[:, :, 0]) > 3).any())

    def test_stop_turn(self):
        d = Driver(torch.zeros(2, len(SIGMA)))
        result = d.step(torch.tensor([[0.0, 0.0], [3.14, 4.0]]), torch.ones(2, 3))
        self.assertEqual(float(result[0, 1]), 0.0)
        self.assertLess(float(result[1, 0]), 0.2)
        self.assertGreater(float(result[1, 0]), 0.0)
        self.assertLess(float(result[1, 1]), 4.0)

    def test_motor_changes_only_on_relevant_inputs(self):
        weights = torch.zeros(1, len(SIGMA))
        weights[:, 14:] = 0.5
        driver = Driver(weights)
        velocity = torch.tensor([[3.0, 0.0, 0.0]])
        for _ in range(8):
            driver.step(torch.tensor([[0.0, 4.0]]), velocity)
        self.assertEqual(driver.motor.abs().max(), 0)
        driver.step(torch.zeros(1, 2), velocity)
        self.assertGreater(driver.motor.min(), 0.1)
        driver.step(torch.tensor([[0.0, 5.0]]), velocity)
        self.assertGreater(driver.motor.min(), 0.1)
        for _ in range(45):
            driver.step(torch.tensor([[0.0, 4.0]]), velocity)
        self.assertEqual(driver.motor.abs().max(), 0)

    def test_scoring(self):
        from control_train import measure, report, suite

        c = suite(0)
        pos = np.zeros((T + 1, c.shape[1], 3))
        pos[:, :, 2] = 1
        pos[1:, :, 0] = np.cumsum(c[:, :, 1].astype(float) / 30, 0)
        self.assertTrue(all(r["passed"] for r in report(measure(pos, c), 0)))
        pos[-1, 0, 2] = 0.59
        r = report(measure(pos, c), 0)[0]
        self.assertEqual(r["up"], 7)
        self.assertFalse(r["passed"])
        pos[-1, 0, 2] = 1
        pos[:, :, 0] *= -1
        self.assertLess(report(measure(pos, c), 0)[0]["score"], 5)

    def test_coasting_blocks_even_high_score(self):
        from control_train import measure, report, suite

        c = suite(0)
        c[:, :, 1] = 0
        pos = np.zeros((T + 1, c.shape[1], 3))
        pos[:, :, 2] = 1
        pos[:, 0, 0] = np.arange(T + 1) / 30
        r = report(measure(pos, c), 0)[0]
        self.assertGreater(r["score"], 80)
        self.assertAlmostEqual(r["coast"], 1.0)
        self.assertFalse(r["passed"])
