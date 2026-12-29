"""Run without GPU to check advancement, history and the exported policy contract."""

import json, unittest
from run import RUNS, accept, passed


def metric():
    return dict(
        scores=[82.0, 77.0, 70.0],
        score=78.0,
        survived=[True] * 8,
        per_trial_error=[0.2] * 8,
        drift=0.04,
        left=1,
        right=-1,
        upright=8,
    )


class TrainingChecks(unittest.TestCase):
    def test_drift_blocks_every_stage(self):
        m = metric()
        self.assertTrue(passed(m, 2))
        m["drift"] = 2
        self.assertFalse(passed(m, 0))
        self.assertFalse(passed(m, 2))

    def test_mirrored_trials(self):
        m = metric()
        m["left"] = -1
        self.assertTrue(passed(m, 0))
        self.assertFalse(passed(m, 1))

    def test_regression(self):
        m = metric()
        m["scores"] = [69.0, 95.0, 99.0]
        self.assertFalse(accept(m, metric(), 2))
        m = metric()
        m["survived"][2] = False
        self.assertFalse(accept(m, metric(), 2))

    def test_persisted_runs(self):
        for path in RUNS.glob("*/status.json"):
            state = json.loads(path.read_text())
            if state["status"] not in ("complete", "graduated"):
                continue
            history = [
                json.loads(s)
                for s in (path.parent / "history.jsonl").read_text().splitlines()
            ]
            self.assertEqual(
                [h["round"] for h in history], list(range(1, state["round"] + 1))
            )
            self.assertEqual(
                max([0] + [h["round"] for h in history if h["retained"]]),
                state["best_round"],
            )
            if state["status"] == "graduated":
                self.assertTrue(passed(state["best"], 2))

    def test_export(self):
        import onnxruntime as ort

        for path in RUNS.glob("*/steering.onnx"):
            policy = ort.InferenceSession(str(path), providers=["CPUExecutionProvider"])
            self.assertEqual(
                [i.name for i in policy.get_inputs()],
                [
                    "body_pos",
                    "body_rot_xyzw",
                    "body_vel",
                    "body_ang_vel",
                    "heading_rad_speed_mps",
                ],
            )
            self.assertEqual(policy.get_outputs()[0].shape[-1], 52)
            self.assertLess(
                json.loads((path.parent / "onnx.json").read_text())["max_abs_error"],
                0.001,
            )


if __name__ == "__main__":
    unittest.main()
