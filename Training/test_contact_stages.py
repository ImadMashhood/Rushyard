import unittest
from unittest.mock import patch
from tempfile import TemporaryDirectory
from pathlib import Path
import numpy as np

import contact_stages as stages
from recovery import contact_plan, protocol, preserves, contact_label
from physics import Bank
import contact_queue as queue


class TestContactProgression(unittest.TestCase):
    def test_schedule(self):
        self.assertEqual(stages.earlier("5-8"), ["5-6", "5-7a", "5-7b"])
        for old, new in zip(protocol(), contact_plan("5-6")):
            np.testing.assert_array_equal(new, old)
        for stage in stages.earlier("5-8")[1:] + ["5-8"]:
            for args in [(), (192, 7421, 0.75)]:
                pulse, start, width, magnitude, bodies, directions = contact_plan(
                    stage, *args
                )
                np.testing.assert_allclose(
                    np.linalg.norm(directions, axis=1), 1, atol=1e-6
                )
                np.testing.assert_allclose(pulse.sum(0), magnitude * width)
                self.assertTrue((start + width + 75 <= 300).all())
                np.testing.assert_array_equal(pulse[:, 0], 0)
        plan = contact_plan("5-8")
        self.assertEqual(contact_label(plan, 6)["site"], "Right shin")
        self.assertEqual(contact_label(plan, 6)["direction"], "back left")

    def test_applied_vectors(self):
        bank = Bank(8)
        try:
            plan = contact_plan("5-8")
            bank.step(np.zeros((8, 52)), plan[3], plan[4:])
            for i, d in enumerate(bank.ds):
                self.assertEqual(d.xfrc_applied.shape[1], 6)
                expected = np.zeros_like(d.xfrc_applied)
                expected[plan[4][i], :2] = plan[3][i] * plan[5][i]
                np.testing.assert_allclose(d.xfrc_applied, expected)
            bank.reset()
            for d in bank.ds:
                self.assertFalse(d.xfrc_applied.any())
        finally:
            bank.close()

    def test_retention(self):
        good = dict(up=True, recovery=0.6)
        baseline = dict(score=77.0, rows=[good], pace=1, passed=False)
        self.assertTrue(preserves(baseline, baseline))
        for change in [
            dict(rows=[dict(up=False, recovery=None)]),
            dict(rows=[dict(up=True, recovery=None)]),
            dict(pace=0),
            dict(score=76.0),
        ]:
            self.assertFalse(preserves({**baseline, **change}, baseline))

    def test_chain(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)

            def complete(stage):
                path = stages.folder(stage)
                path.mkdir()
                (path / "policy-9.pt").touch()
                queue.put(
                    path / "progress.json",
                    dict(status="Finished", round=100, limit=100, best=9),
                )

            calls = []

            class Worker:
                def __init__(self, cmd):
                    stage = cmd[cmd.index("--stage") + 1]
                    calls.append(stage)
                    complete(stage)
                    self.returncode = 0

                def poll(self):
                    return self.returncode

            with (
                patch.object(stages, "RUNS", root),
                patch.object(queue, "RUNS", root),
                patch.object(queue, "QUEUE", root / "queue.json"),
                patch.object(queue.signal, "signal"),
                patch.object(queue.subprocess, "Popen", Worker),
            ):
                queue.launch()
                self.assertEqual(calls, [])
                complete("5-6")
                queue.launch()
                queue.launch()
                self.assertEqual(calls, ["5-7a", "5-7b", "5-8"])
