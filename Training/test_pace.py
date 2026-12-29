import json
import unittest
from types import SimpleNamespace

import numpy as np
import torch

import pace
import skill_match
from athlete import BONES
from drills import running_codes
from pathway import PLAN
from skill_drawings import OUT, SOURCES


class PaceTests(unittest.TestCase):
    def test_speed_protection(self):
        a = torch.nn.Linear(6, 2)
        b = torch.nn.Linear(6, 2)
        obs = torch.zeros(3, 3)
        goal = torch.zeros_like(obs)
        goal[:, 2] = torch.tensor([2.9, 3.875, 5]) / 1.375 - 1
        new = running_codes(a, None, obs, goal)
        old = running_codes(b, None, obs, goal)
        mix = running_codes(a, b, obs, goal)
        torch.testing.assert_close(mix[0], old[0])
        torch.testing.assert_close(mix[1], 0.5 * (old[1] + new[1]))
        torch.testing.assert_close(mix[2], new[2])

    def test_steps_and_plateau(self):
        a = pace.practice(6.0, 5.0, 441)
        self.assertEqual(a["speed"], 4.5)
        for rnd, expected in [(450, 4.75), (455, 5), (460, 5.15)]:
            self.assertTrue(pace.step_speed(a, rnd, True))
            self.assertEqual(a["speed"], expected)
        self.assertFalse(pace.step_speed(a, 483, False))
        self.assertTrue(pace.step_speed(a, 484, False))
        self.assertGreater(a["speed"], 5)
        self.assertLess(a["speed"], 5.15)
        for i in range(20):
            pace.step_speed(a, 485 + i, True)
        self.assertEqual(a["speed"], 6)
        self.assertFalse(pace.step_speed(a, 520, True))
        self.assertFalse(
            pace.qualified({"score": 94, "up": 8, "errors": [0.4], "drift": [0.1]})
        )

    def test_rollin(self):
        rng = np.random.default_rng(15)
        cmd, _ = pace.commands(5, 256, rng)
        pool = np.ones((2, 18, 117))
        pool[0, :, 59] = 3.92
        pool[1, :, 59] = 4.77
        pool[:, :, 60] = 0.13
        states = pace.moving_starts(pool, cmd, rng)
        self.assertEqual(states.shape, (64, 117))
        np.testing.assert_allclose(states[:, 60], 0.13)
        np.testing.assert_allclose(states[:, :2], 0)
        self.assertTrue((states[:32, 59] == 3.92).all())
        self.assertTrue((states[32:, 59] > 4.7).all())
        self.assertTrue((cmd[-1, 192:224, 1] > 4.7).all())
        self.assertTrue((cmd[-1, :128, 1] < 4).any())

    def test_standing_mix(self):
        self.assertEqual(pace.start_counts(256), (192, 32, 32))
        cmd, _ = pace.commands(5.35, 256, np.random.default_rng(12))
        self.assertTrue((cmd[0, 192:224, 1] == 4).all())
        self.assertTrue((cmd[0, 224:, 1] > 5).all())
        self.assertTrue((cmd[0, 128:192:4, 1] > 5).all())

    def test_completion_reward(self):
        alive = torch.tensor([[True, True], [True, True], [False, True], [False, True]])
        r = pace.completion_reward(torch.ones(3, 2), alive)
        torch.testing.assert_close(
            r, torch.tensor([[1.0, 1.0], [-8.0, 1.0], [0.0, 5.0]])
        )

    def test_candidate_backoff(self):
        a = pace.practice(6, 5, 0)
        base = pace.schedule(a, 0)
        for i in range(3):
            self.assertFalse(pace.rollback_due(a, 0, False))
        self.assertLess(pace.schedule(a, 0), base)
        self.assertTrue(pace.rollback_due(a, 0, False))
        self.assertEqual(a["resets"], [1, 0])
        self.assertLess(pace.schedule(a, 0), base)
        pace.rollback_due(a, 1, False)
        pace.rollback_due(a, 1, True)
        self.assertEqual(a["stall"], [0, 0])

    def test_flying_pool_uses_stable_strides(self):
        data = np.ones((70, 3, 117))
        data[:, :, 0] = np.arange(70)[:, None] * 5.35 / 30
        data[:, :, 60] = 0.1
        data[:, 0, 2] = 0.5
        data[:, 1, 2] = 1.1
        data[20, 1, 2] = 0.5
        data[:, 2, 59] = 5.64
        sampled = pace.flying_pool(data, 5.35, 16)
        np.testing.assert_allclose(sampled[:, 59], 5.64)
        np.testing.assert_allclose(sampled[:, 60], 0.1)
        self.assertIsNone(pace.flying_pool(data[:, :2], 5.35, 8))

    def test_tiny_steps(self):
        from pace_plan import forecast

        a = pace.practice(6, 5, 0)
        a.update(speed=5.40, passed=5.35, start=606, delta=0.05)
        self.assertTrue(pace.step_speed(a, 841, False))
        self.assertEqual(a["speed"], 5.36)
        self.assertFalse(pace.step_speed(a, 865, False))
        out = forecast({"pace": a, "round": 865, "practiceSpeed": 5.36})
        self.assertEqual(out["targets"][:5], [5.37, 5.38, 5.39, 5.40, 5.45])
        self.assertEqual(out["targets"][-1], 6.0)

    def test_durations(self):
        from collections import Counter

        from pace_plan import seconds

        for branch in (0, 1):
            self.assertEqual(
                Counter(seconds(i) for i in range(branch, 20, 2)),
                {3: 2, 5: 5, 8: 2, 10: 1},
            )
        for seconds_ in (3, 5, 8, 10):
            cmd, f = pace.commands(5.36, 256, np.random.default_rng(8), seconds_)
            self.assertEqual(cmd.shape, (30 * seconds_, 256, 2))
            self.assertEqual(f.shape, cmd.shape[:2])
        self.assertEqual(len(pace.commands(5.36, 8)[0]), 150)

    def test_speed_regulation(self):
        pos = torch.zeros(151, 4, 1, 3)
        pos[:, :, 0, 0] = (
            torch.arange(151)[:, None] / 30 * torch.tensor([5.0, 5.4, 4.6, 5.0])
        )
        pos[:, 3, 0, 1] = torch.arange(151) / 30 * 0.4
        scores = pace.regulation(pos, torch.full((150, 4), 5.0))
        self.assertEqual(scores.shape, (150, 4))
        self.assertTrue(torch.all(scores[14:, 0] > 0.999))
        self.assertTrue(torch.all(scores[14:, 1:] < 0.5))
        torch.testing.assert_close(scores[-1, 1], scores[-1, 2], atol=1e-5, rtol=1e-5)

    def test_independent_leaders(self):
        a = {"up": 8, "score": 78, "errors": [0.356], "seconds_up": 5, "drift": [0.6]}
        b = dict(a, score=77, errors=[0.333], drift=[0.7])
        first = pace.specialist_ranks(a)
        second = pace.specialist_ranks(b)
        self.assertGreater(first["balance"], second["balance"])
        self.assertLess(first["accuracy"], second["accuracy"])
        self.assertFalse(pace.qualified(b))

    def test_threshold_and_variable_replays(self):
        from sprint import gate, training_clip

        m = {
            "score": 79.99,
            "up": 8,
            "target": [3.5] * 8,
            "errors": [0.1] * 8,
            "drift": [0.2] * 8,
        }
        self.assertFalse(gate(m) or pace.qualified(m))
        m["score"] = 80
        self.assertTrue(gate(m) and pace.qualified(m))
        m["up"] = 7
        self.assertFalse(gate(m) or pace.qualified(m))
        for duration in [3, 5, 8, 10]:
            pos = torch.ones((duration * 30 + 1, 8, 53, 3))
            pos[-1, 0, 0, 2] = 0.59
            clip = training_clip(pos)
            self.assertEqual(len(clip["tracks"][0]), duration * 30 + 1)
            self.assertEqual(clip["falls"], [duration * 30, None])
            cmd, _ = pace.commands(3.5, 256, np.random.default_rng(1), duration)
            self.assertAlmostEqual(float(cmd[0, 192, 1]), 3.1, places=5)

    def test_reference_identity(self):
        self.assertEqual(list(BONES), skill_match.JOINTS)
        self.assertEqual(set(SOURCES), {n for g, n, _ in PLAN if 6 <= g <= 8})
        with np.load(OUT / "skeletons.npz") as db:
            for n in SOURCES:
                x = db[n][:, :1]
                self.assertEqual(x.shape[-2:], (25, 3))
                match = skill_match.match(n, x, [len(x) // 2])
                self.assertGreater(match[0], 0.999, n)
                y = x.copy()
                y[:, :, 0, 2] = 0
                self.assertEqual(skill_match.match(n, y, [20])[0], 0.0)
                sim = np.zeros((151, 2, 1, 53, 3))
                sim[:, :, 0, skill_match.JOINTS] = x[np.arange(151) % len(x), :, :23]
                score = skill_match.score(
                    SimpleNamespace(name=n, control=0, n=2, gen=6), sim
                )
                self.assertTrue(np.isfinite(score).all())
                self.assertEqual(len(score), 2)

    def test_legacy_viewer_uses_same_tracks(self):
        src = (
            (OUT / "Legacy.html")
            .read_text()
            .split("const {names,chains,catalog}=", 1)[1]
        )
        data = json.JSONDecoder().raw_decode(src)[0]
        self.assertEqual(len(data["catalog"]), 18)
        with np.load(OUT / "skeletons.npz") as db:
            for d in data["catalog"]:
                np.testing.assert_allclose(
                    np.array(d["frames"]) / 1000, db[d["name"]], atol=0.000501
                )


class PeakTests(unittest.TestCase):
    def test_target_and_real_peak(self):
        from pathway import FIRST_SKILL, PEAK_LEVEL
        from sprint import drills, gate, progress

        self.assertEqual(
            PLAN[PEAK_LEVEL - 1 : PEAK_LEVEL + 2],
            [(5, "Sprint", 10.0), (5, "Sprint", 10.5), (5, "Brake", 6.0)],
        )
        self.assertEqual(PLAN[FIRST_SKILL], (6, "Cut", 4.0))
        cmd, _ = drills(PEAK_LEVEL, 8)
        self.assertEqual(cmd[0, -1, 1], 10.5)
        pos = torch.ones((151, 8, 1, 3), dtype=torch.float64)
        clock = torch.arange(151, dtype=torch.float64) / 30
        pos[:, :, 0, 0] = clock[:, None] * torch.tensor(cmd[0, :, 1])
        m = progress([pos], cmd)
        self.assertTrue(pace.qualified(m) and gate(m))
        pos[:, -1, 0, 0] = clock * 10.44
        m = progress([pos], cmd)
        self.assertFalse(pace.qualified(m) or gate(m))
        self.assertAlmostEqual(m["peak_speed"], 10.44)
        self.assertLessEqual(
            pace.commands(10.5, 256, np.random.default_rng(9))[0].max(), 10.5
        )

    def test_live_projection(self):
        from copy import deepcopy

        from pace_plan import forecast

        a = pace.practice(6, 5, 441)
        a.update(passed=4.85, speed=5, start=484)
        state = {"round": 497, "pace": a, "practiceSpeed": 5}
        snapshot = deepcopy(state)
        projection = forecast(state)
        self.assertEqual(state, snapshot)
        self.assertEqual(projection["targets"], [5.15, 5.3, 5.45, 5.6, 5.75, 5.9, 6.0])
        self.assertEqual((projection["review"], projection["fallback"]), (508, 4.95))
        b = pace.practice(10.5, 10, 800)
        projection = forecast({"round": 808, "pace": b, "practiceSpeed": 10})
        self.assertEqual(projection["targets"], [10.15, 10.30, 10.45, 10.50])
