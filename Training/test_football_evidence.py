"""Football evidence regressions, independent of the running training process."""

import json
import unittest
from types import SimpleNamespace

import numpy as np

from football_evidence import (
    DATA,
    body_hit,
    calibration,
    carry_quality,
    contact_quality,
    plant_quality,
    shape,
)


class FootballTests(unittest.TestCase):
    def test_football_catalog_and_viewer(self):
        catalog = json.loads(DATA.read_text())
        html = DATA.with_name("Skeletons.html").read_text()
        self.assertEqual(
            json.JSONDecoder().raw_decode(html.split("const library=")[1])[0], catalog
        )
        self.assertEqual(len(catalog["joints"]), 26)
        for c in catalog["clips"]:
            self.assertIn(c["source"], ("combine", "629070"))
            if c["gen"] in (8, 9):
                self.assertEqual(len(c["roles"]), 2)
            poses = np.array([f["poses"] for f in c["frames"]])
            self.assertEqual(poses.shape[1:], (len(c["roles"]), 26, 3))
            self.assertTrue(np.isfinite(poses).all())
            self.assertTrue((np.diff([f["t"] for f in c["frames"]]) == 1).all())
            self.assertTrue(((poses[..., 2] >= 0) & (poses[..., 2] <= 1)).all())
            if len(c["roles"]) == 2:
                delta = np.linalg.norm(poses[:, 0, :, :2] - poses[:, 1, :, :2], axis=2)
                self.assertGreater(np.median(delta, axis=1).min(), 8)
            if c.get("upper"):
                self.assertTrue((poses[:, :, 13:17, 2] == 0).all())
        heights, times = calibration()
        np.testing.assert_allclose(heights, [0.404, 0.596], atol=0.002)
        np.testing.assert_allclose(times, [0.12, 0.247], atol=0.002)

    def test_no_legacy_reward(self):
        pos = np.zeros((151, 1, 1, 53, 3))
        for gen, name in (
            (6, "Spin"),
            (6, "Backpedal"),
            (6, "Shuffle"),
            (6, "Pivot"),
            (8, "Absorb"),
        ):
            arena = SimpleNamespace(gen=gen, name=name, control=0, count=1)
            values = np.array([0.25])
            details, result = shape(arena, pos, values)
            self.assertEqual(details, {})
            np.testing.assert_array_equal(result, values)

    def test_plant_requires_release_and_balance(self):
        ground = np.zeros((150, 4, 2), bool)
        ground[49:55, 0:2, 0] = True
        ground[49:, 2, 0] = True
        ground[10:16, 3, 1] = True
        up = np.ones((150, 4), bool)
        up[50:, 1] = False
        np.testing.assert_allclose(plant_quality(ground, 52, up), [1, 0, 0, 0])

    def test_handoff_requires_new_owner_and_retention(self):
        a = SimpleNamespace(
            owners=np.zeros((150, 4), int),
            balls=np.zeros((150, 4, 3)),
            name="Handoff",
            event=np.array([1, 0, 1, 1], bool),
            drop=np.array([0, 0, 1, 0], bool),
        )
        a.owners[60:, 0] = 1
        a.owners[60:, 2] = 1
        a.owners[-10:, 2] = -1
        pos = np.ones((151, 4, 2, 53, 3))
        a.balls[:] = 1
        result = carry_quality(a, pos, np.ones((150, 4), bool))
        np.testing.assert_allclose(result, [1, 0.35, 0.35, 0.35])

    def test_real_target_for_contact(self):
        for reverse in (False, True):

            def pair(x, y, rev=reverse):
                ids = [1 + x, 54 + y]
                return np.array([ids[::-1] if rev else ids])

            self.assertTrue(body_hit("Grip", pair(26, 9)))
            self.assertFalse(body_hit("Grip", pair(26, 26)))
            self.assertFalse(body_hit("Low tackle", pair(9, 40)))
            self.assertTrue(body_hit("Low tackle", pair(40, 9)))
            self.assertFalse(body_hit("Stiff arm", pair(9, 9)))
            self.assertTrue(body_hit("Stiff arm", pair(26, 9)))

    def test_wrap_requires_sustained_grip_and_body_hit(self):
        a = SimpleNamespace(
            body_contact=np.zeros((150, 4), bool),
            name="Wrap",
            ground=np.ones((150, 4, 2), bool),
            control=1,
            gripping=np.ones((150, 4), bool),
        )
        a.body_contact[60:65, 0:3] = True
        a.gripping[61:, 1] = False
        a.gripping[:, 2] = False
        pos = np.ones((151, 4, 2, 53, 3))
        np.testing.assert_allclose(contact_quality(a, pos), [1, 0.25, 0, 0])

    def test_failed_stiff_arm_has_no_credit(self):
        a = SimpleNamespace(
            body_contact=np.ones((150, 2), bool),
            name="Stiff arm",
            ground=np.ones((150, 2, 2), bool),
            control=0,
            down=np.array([False, True]),
            event=np.ones(2, bool),
            drop=np.zeros(2, bool),
        )
        pos = np.ones((151, 2, 2, 53, 3))
        pos[:, :, 0, 22, 0] = 0.4
        np.testing.assert_allclose(contact_quality(a, pos), [1, 0])
