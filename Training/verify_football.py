"""Exercise G6–9 mechanics without updating the policy, optimizer or run files."""

import argparse
from pathlib import Path

import numpy as np
import torch

from export import load
from football import FEATURES, Skill, parent_skill
from pathway import PLAN


@torch.no_grad()
def verify(folder):
    policy, checkpoint = load(folder)
    print("Read-only physics checks using saved round", checkpoint, flush=True)
    torch.set_float32_matmul_precision("high")
    for level, (gen, name, _) in enumerate(PLAN):
        if not 6 <= gen <= 9:
            continue
        skill = Skill(policy, level, lanes=2)
        try:
            weights = parent_skill(name, {})
            batch = np.broadcast_to(weights.numpy(), (2, FEATURES, 40))
            metrics, poses, scores = skill.arena.simulate(skill.act, batch, 0, 1.0)
            assert poses.shape == (151, 53, 3) and np.isfinite(poses).all()
            assert np.isfinite(scores).all() and np.all((scores >= 0) & (scores <= 1))
            assert "pose_match" not in metrics
            w = metrics.get("mechanic_weight", 0)
            base = np.array(metrics["per_trial"])
            aux = np.array(metrics.get("mechanic_by_lane", 0))
            np.testing.assert_allclose(scores, (1 - w) * base + w * aux)
            print(
                gen,
                name,
                round(metrics["score"], 2),
                metrics.get("mechanic", "Gameplay only"),
                round(float(aux.mean()), 3),
                flush=True,
            )
        finally:
            skill.close()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    verify(parser.parse_args().folder)
