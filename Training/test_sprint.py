"""Gen 5 checks that never update the controller."""

import unittest

import numpy as np
import torch

from physics import Bank
from sprint import STAGES, advantages, drills, gate, progress, review_block
from sprint_reference import retarget
from turf import set_grip


class SprintTests(unittest.TestCase):
    def test_migrate_and_resume(self):
        history = [{"level": 2}] * 41 + [{"level": 3}] * 109
        state = {
            "level": 3,
            "round": 150,
            "stale": 35,
            "bestRound": 115,
            "history": history,
        }
        self.assertEqual(review_block(state, 100), "refocus")
        self.assertEqual(state["block"]["used"], 0)
        history.extend([{"level": 3}] * 99)
        state.update(round=249, stale=99)
        self.assertIsNone(review_block(state, 100))
        self.assertEqual(state["block"]["used"], 99)
        history.append({"level": 3})
        state.update(round=250, stale=100)
        self.assertEqual(review_block(state, 100), "pause")

    def test_improving_and_new_stage(self):
        state = {
            "level": 2,
            "round": 100,
            "stale": 3,
            "bestRound": 97,
            "history": [{"level": 2}] * 100,
        }
        self.assertEqual(review_block(state, 100), "extend")
        self.assertEqual(state["block"]["number"], 2)
        state.update(level=3, round=101)
        state["history"].append({"level": 2})
        self.assertIsNone(review_block(state, 100))
        self.assertEqual(state["block"]["total"], 0)
        self.assertEqual(state["block"]["number"], 1)

    def test_focus_keeps_evaluation_fixed(self):
        normal, _ = drills(3, 8)
        focused, _ = drills(3, 8, hard=5.0, focused=True)
        np.testing.assert_array_equal(normal, focused)
        training, _ = drills(3, 256, np.random.default_rng(5), 5.0, True)
        self.assertGreaterEqual(training[0, 3::6, 1].min(), 4.7)

    def test_grip(self):
        b = Bank(1)
        orig = b.m.geom_friction.copy()
        shoes = set_grip(b.m, 0.95)
        np.testing.assert_array_equal(b.m.geom_friction[~shoes], orig[~shoes])
        self.assertTrue((b.m.geom_condim[shoes] == 6).all())
        self.assertTrue((b.m.geom_friction[shoes] > orig[shoes]).all())
        b.close()

    def test_fall_ends_credit(self):
        r = torch.tensor([[1.0], [-4.0], [5.0]])
        alive = torch.tensor([[True], [True], [False], [False]])
        a = advantages(r, torch.zeros_like(r), alive, 1.0, 1.0)
        self.assertEqual(a[0].item(), -3.0)

    def test_strides(self):
        p, q, v, w = retarget([3.5, 4.5, 8.0], 150)
        for x in p, q, v, w:
            self.assertTrue(np.isfinite(x).all())
        np.testing.assert_allclose(np.linalg.norm(q, axis=-1), 1, atol=1e-5)
        np.testing.assert_allclose(
            v[:, 75:155, 0, 0].mean(1), [3.5, 4.5, 8.0], atol=0.25
        )
        for i, speed in enumerate([3.5, 4.5, 8.0]):
            single = retarget([speed], 150)
            np.testing.assert_allclose(single[3][0], w[i], atol=1e-5)

    def test_fall_disqualifies(self):
        cmd, _ = drills(0, 8)
        pos = torch.ones(151, 8, 1, 3)
        pos[:, :, 0, 0] = torch.arange(151)[:, None] / 30 * torch.tensor(cmd[0, :, 1])
        self.assertTrue(gate(progress([pos], cmd)))
        pos[30, 0, 0, 2] = 0.5
        self.assertFalse(gate(progress([pos], cmd)))

    def test_disruption(self):
        cmd, f = drills(STAGES.index(("Shove", 6.0)), 8)
        self.assertTrue(((f != 0).sum(0) == 3).all())
        self.assertLess(f.min(), 0)
        self.assertGreater(f.max(), 0)
        cmd, f = drills(STAGES.index(("Brake", 6.0)), 8)
        self.assertEqual(set(cmd[-1, :, 1]), {0.0, 2.75})


class ProgressionChecks(unittest.TestCase):
    def test_legacy_and_successor_gate(self):
        from sprint import FIRST_SKILL, PEAK_LEVEL, compatible, verify_progress

        current = {"stages": STAGES, "version": 3, "prior": "example"}
        old = STAGES[:PEAK_LEVEL] + STAGES[PEAK_LEVEL + 1 :]
        saved = {**current, "version": 1, "stages": old[: FIRST_SKILL - 1]}
        legacy = {**current, "version": 2, "stages": old}
        self.assertTrue(compatible(legacy, current, 4))
        self.assertFalse(compatible(legacy, current, PEAK_LEVEL))
        self.assertTrue(compatible(saved, current))
        self.assertFalse(compatible({**saved, "prior": "other"}, current))
        state = {
            "history": [{"level": i, "advanced": True} for i in range(FIRST_SKILL)],
            "level": FIRST_SKILL,
            "round": FIRST_SKILL,
        }
        verify_progress(state)
        state["history"][-1]["advanced"] = False
        with self.assertRaises(ValueError):
            verify_progress(state)
        self.assertFalse(gate({"score": 90, "success": 5}))
        self.assertTrue(gate({"score": 75, "success": 6}))

    def test_partial_survival_does_not_pass(self):
        from sprint import bridge_speeds, rank

        cmd, _ = drills(4, 8)
        pos = torch.ones(151, 8, 1, 3)
        pos[149:, :, 0, 2] = 0.4
        late = progress([pos], cmd)
        pos[15:, :, 0, 2] = 0.4
        early = progress([pos], cmd)
        self.assertGreater(rank(late), rank(early))
        self.assertFalse(gate(late))
        bridge_speeds(cmd, 4, 0, np.random.default_rng(12))
        self.assertTrue((cmd[:, :4, 1] < 5.5).all())
        self.assertEqual(cmd[-1, -1, 1], 6.0)

    def test_record_attempt_separate_from_retained(self):
        import json
        import tempfile
        from pathlib import Path

        from sprint import record_attempt

        with tempfile.TemporaryDirectory() as folder:
            state = {
                "name": "Run",
                "level": 4,
                "top": 6.0,
                "before": [1],
                "after": [2],
                "bestRound": 174,
            }
            record_attempt(Path(folder), state, 347, {}, [3])
            self.assertEqual(state["after"], [2])
            self.assertEqual(state["latestFrames"], [3])
            data = json.loads((Path(folder) / "attempts/347.json").read_text())
            self.assertEqual(data["frameRound"], 347)
            self.assertEqual(data["after"], [3])

    def test_skill_lineage(self):
        from football import actors, parent_skill
        from pathway import PLAN

        skills = {"Cut": torch.ones((22, 40))}
        carry = parent_skill("Carry", skills)
        carry.zero_()
        self.assertEqual(float(skills["Cut"].max()), 1.0)
        self.assertEqual(actors(len(PLAN) - 1), 14)
        self.assertEqual(actors(PLAN.index((9, "Wrap", 3.0))), 2)


class Rechecks(unittest.TestCase):
    def run_checks(self, level, overrides, speed=None):
        from sprint import recheck_failure

        self.ran = []

        def trial(i, grip):
            self.ran.append((i, grip))
            metrics = {"up": 8, "errors": [0.2], "drift": [0.1], "score": 80}
            metrics.update(overrides.get((i, grip), {}))
            return metrics, []

        return recheck_failure(level, True, speed, trial)

    def test_provisional_scores(self):
        cases = {
            (2, 1): {"score": 77},
            (3, 0.95): {"score": 78},
            (3, 1.05): {"score": 78},
        }
        self.assertIsNone(self.run_checks(3, cases))
        self.assertEqual(len(self.ran), 5)
        self.assertIn("need 77", self.run_checks(3, {(2, 1): {"score": 76.99}}))
        self.assertIn("High grip", self.run_checks(3, {(3, 1.05): {"score": 77.99}}))
        self.assertIn("7/8", self.run_checks(3, {(2, 1): {"up": 7}}))
        self.assertIn("error", self.run_checks(4, {(4, 0.95): {"errors": [0.3]}}))
        self.assertIsNone(self.run_checks(4, cases, 4.5))
        self.assertEqual(self.ran, [(0, 1), (1, 1)])

    def test_graduation(self):
        from sprint import FIRST_SKILL

        last = FIRST_SKILL - 1
        self.assertIsNone(self.run_checks(last, {}))
        self.assertEqual(len(set(self.ran)), 3 * FIRST_SKILL - 1)
        for key in ((1, 1), (4, 0.95), (last, 1.05)):
            self.assertIn("need 80", self.run_checks(last, {key: {"score": 79.99}}))
        self.assertIn("error", self.run_checks(last, {(4, 1): {"errors": [0.3]}}))


class EnduranceTests(unittest.TestCase):
    def test_late_fall_even_if_runner_recovers(self):
        from sprint import (
            endurance_clip,
            endurance_commands,
            endurance_failure,
            endurance_result,
        )

        cmd, _ = endurance_commands(4, 5.35, 8)
        pos = torch.ones(301, 8, 53, 3)
        pos[:, :, 0, 0] = torch.arange(301)[:, None] / 30 * torch.tensor(cmd[0, :, 1])
        self.assertIsNone(endurance_failure(endurance_result([pos], cmd, 5.35)))
        pos[222, 3, 0, 2] = 0.60
        self.assertTrue(gate(progress([pos[:151]], cmd[:150])))
        result = endurance_result([pos], cmd, 5.35)
        self.assertEqual(result["up"], 7)
        self.assertFalse(result["passed"])
        self.assertIn("7.40 s", endurance_failure(result))
        video = endurance_clip(pos, result)
        self.assertEqual(video["lanes"], [4, 8])
        self.assertEqual(video["falls"], [222, None])
        self.assertEqual(len(video["tracks"][0]), 301)
        pos[300, 7, 0, 2] = 0.58
        self.assertEqual(endurance_result([pos], cmd, 5.35)["up"], 6)
        with self.assertRaises(ValueError):
            endurance_result([pos[:151]], cmd[:150], 5.35)

    def test_endurance_preserves_goal_drills(self):
        from sprint import FIRST_SKILL, endurance_commands

        for level in range(FIRST_SKILL):
            cmd, force = endurance_commands(level, STAGES[level][1], 8)
            c, f = drills(level, 8)
            np.testing.assert_equal(cmd[:150], c)
            np.testing.assert_equal(force[:150], f)
            self.assertTrue((cmd[150:] == c[-1]).all())
            self.assertFalse(force[150:].any())

    def test_migrate_active_win_once(self):
        from sprint import enable_endurance

        a = {
            "wins": [{"round": 1, "speed": 5.15}, {"round": 2, "speed": 5.35}],
            "speed": 5.36,
        }
        s = {
            "round": 2,
            "pace": a,
            "history": [{"endurance": {"up": 8}}, {"endurance": {"up": 6}}],
        }
        self.assertTrue(enable_endurance(s))
        self.assertEqual(a["speed"], 5.35)
        self.assertEqual(a["passed"], 5.15)
        self.assertEqual(s["reopened"], [2])
        self.assertEqual(len(s["history"]), 2)
        self.assertFalse(enable_endurance(s))
