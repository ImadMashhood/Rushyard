"""Gen 5 practice between the fixed race tests. All speeds in metres per second."""

from functools import lru_cache
from pathlib import Path

import mujoco as mj
import numpy as np
import torch

from pace_plan import practice, step_speed
from pathway import PEAK_SPEED

__all__ = [
    "Measurements",
    "commands",
    "contacts",
    "diagnostics",
    "flying_pool",
    "moving_starts",
    "pose_match",
    "practice",
    "qualified",
    "quality",
    "regulation",
    "schedule",
    "specialist_ranks",
    "stability",
    "step_speed",
]

# CMU canonical right then left thigh, shin, shoe, upper arm and forearm.
BASE = [39, 40, 43, 22, 23, 47, 48, 51, 32, 33]
TIP = [40, 43, 44, 23, 26, 48, 51, 52, 33, 36]


@lru_cache(maxsize=2)
def library(device):
    with np.load(Path(__file__).parent / "references/cmu/strides.npz") as f:
        return tuple(
            torch.as_tensor(f[k], device=device, dtype=torch.float32)
            for k in ("cycles", "speeds", "periods")
        )


def pose_match(pos, speed):
    """Exponential mean square difference in unit directions, allowing phase shifts.
    Match a short sequence, not just the single closest snapshot.
    """
    cycles, speeds, periods = library(pos.device)
    dirs = torch.nn.functional.normalize(pos[:, :, TIP] - pos[:, :, BASE], dim=-1)
    mix = ((speed - speeds[0]) / (speeds[1] - speeds[0])).clamp(0, 1)
    # Interpolate the two similarity curves, searching one shared phase.
    sims = dirs.flatten(2) @ cycles.flatten(2).flatten(0, 1).T / len(BASE)
    slow, fast = sims.chunk(2, -1)
    now = torch.lerp(slow, fast, mix[..., None])
    offset = (3 * 64 / (30 * torch.lerp(periods[0], periods[1], mix))).round().long()
    phases = torch.arange(64, device=pos.device)
    score = now.clone()
    score[3:] = 0.65 * now[3:] + 0.35 * now[:-3].gather(
        2, (phases - offset[3:, :, None]) % 64
    )
    return torch.exp(-6 * (1 - score.amax(-1)).clamp_min(0))


def quality(m):
    # Training selection only. Never promote a fall via this continuous metric.
    return (
        0.4 * m["seconds_up"] / 5
        + 0.2 * m["up"] / 8
        + 0.2 * m["score"] / 100
        + 0.15 * m["tracking"]
        + 0.05 * m["pose_match"]
    )


PASS_SCORE = 80
RETENTION_SCORE = 77
GRIP_SCORE = 78


def failure(m, error_limit=0.30, required=PASS_SCORE):
    if m["up"] != 8:
        return f"{m['up']}/8 upright"
    if not m["score"] >= required:
        return f"{m['score']:.3f} pts, need {required}"
    if not max(m["errors"]) < error_limit:
        return f"error {max(m['errors']):.3f} m/s, need under {error_limit:.2f}"
    if not max(m["drift"]) < 1.25:
        return f"drift {max(m['drift']):.3f} m, need under 1.25"
    if m.get("target", [None])[-1] == PEAK_SPEED and not m["peak_speed"] >= PEAK_SPEED:
        return f"peak {m['peak_speed']:.3f} m/s, need {PEAK_SPEED:.2f}"
    return None


def qualified(m, error_limit=0.30):
    return failure(m, error_limit) is None


def rolling_speed(speed):
    return min(4.0, speed - 0.4)


def start_counts(n):
    """Three quarters from rest. The remainder split evenly between moving starts."""
    moving = n // 8
    return n - 2 * moving, moving, moving


def commands(speed, n, rng=None, seconds=5):
    cmd = np.zeros((seconds * 30, n, 2), "f")
    force = np.zeros((seconds * 30, n), "f")
    if rng is None:
        cmd[:, :, 1] = np.linspace(speed - 0.25, speed, n)
        return cmd, force
    standing, rolling, _ = start_counts(n)
    cmd[:, :, 1] = rng.uniform(speed - 0.2, min(PEAK_SPEED, speed + 0.04), n)
    cmd[:, ::4, 1] = speed
    cmd[:, 1:standing:4, 1] = rng.uniform(3.15, speed, len(range(1, standing, 4)))
    ramp = np.linspace(0, 1, 60)[:, None]
    start = rolling_speed(speed)
    cmd[:60, standing : standing + rolling, 1] = (
        start + (cmd[-1, standing : standing + rolling, 1] - start) * ramp
    )
    return cmd, force


def moving_starts(pool, cmd, rng):
    n = cmd.shape[1]
    _, q, _ = start_counts(n)
    # Translation on flat turf is invariant. Keep every joint and root
    # velocity paired with its actual stride phase, including lateral motion.
    rows = np.concatenate(
        [states[rng.integers(len(states), size=q)] for states in pool]
    )
    rows[:, :2] = 0
    return rows


def flying_pool(states, speed, count):
    """Select whole strides that remained stable for half a second on each side."""
    # Samples at 30 Hz. Estimate speed over the previous half second,
    # independently of instantaneous pelvis velocity within a stride.
    center = states[15:-15]
    measured = (center[:, :, 0] - states[:-30, :, 0]) * 2
    stable = np.logical_and.accumulate(states[:, :, 2] > 0.60, axis=0)[30:]
    good = stable & (center[:, :, 2] > 0.76) & (np.abs(center[:, :, 60]) < 0.85)
    if not good.any():
        return None
    # Prefer runs near target, with random sampling across stride phases.
    delta = np.abs(measured[good] - speed)
    top = delta <= max(0.25, np.quantile(delta, 0.25))
    pool = center[good][top]
    return pool[np.linspace(0, len(pool) - 1, count).astype(int)].copy()


def regulation(pos, speed):
    """Half-second velocity tracking, averaged across a stride in the field plane."""
    xy = pos[:, :, 0, :2]
    achieved = (xy[15:] - xy[:-15]) * 2
    totals = torch.nn.functional.pad(speed.cumsum(0), (0, 0, 1, 0))
    target = (totals[15:] - totals[:-15]) / 15
    error = (achieved[..., 0] - target).square() + achieved[..., 1].square()
    return torch.nn.functional.pad(torch.exp(-error / 0.18), (0, 0, 14, 0))


def specialist_ranks(m):
    # Rank on the same five-second benchmark. Full survival takes priority.
    return {
        "accuracy": [m["up"], -max(m["errors"]), m["score"]],
        "balance": [m["up"], m["seconds_up"], -max(m["drift"]), m["score"]],
    }


def schedule(a, branch):
    base = (1.1e-5, 2.1e-5)[branch]
    # Reduce after two misses. Preserve a smaller step after each rollback.
    return (
        base
        * (0.5 if a["stall"][branch] >= 2 else 1.0)
        * max(0.4, 0.8 ** a["resets"][branch])
    )


def rollback_due(a, branch, improved):
    a["stall"][branch] = 0 if improved else a["stall"][branch] + 1
    if a["stall"][branch] < 4:
        return False
    a["stall"][branch] = 0
    a["resets"][branch] += 1
    return True


def completion_reward(reward, alive):
    # Pay once on the fall transition. No points after a fall or for getting up.
    shaped = torch.where(alive[1:], reward, -8.0)
    shaped[-1] += 4.0 * alive[-1]
    return torch.where(alive[:-1], shaped, 0.0)


def stability(pos, vel, omega, com):
    """Dense GPU shaping, with near-ground proxies and the physical whole-body COM."""
    feet = pos[:, :, [43, 44, 51, 52]]
    low = feet[..., 2] < feet.new_tensor([0.075, 0.035, 0.075, 0.035])
    weights = low.float()
    support = (feet[..., 0] * weights).sum(-1) / weights.sum(-1).clamp_min(1)
    gap = torch.where(low.any(-1), (com[..., 0] - support).abs(), 0.0)
    pitch = pos[:, :, 16, 0] - pos[:, :, 0, 0]
    angular = omega[:, :, 9, 1]
    drop = (-vel[:, :, 0, 2] - 0.55).clamp_min(0)
    # Allow normal forward lean and flight. Penalize runaway pitch and hip collapse.
    risk = (
        6 * (pitch - 0.32).clamp_min(0)
        + 3 * (gap - 0.38).clamp_min(0)
        + 6 * (0.78 - pos[:, :, 0, 2]).clamp_min(0)
        + 0.25 * drop
        + 0.12 * (angular - 1.5).clamp_min(0)
    )
    recovery = torch.diff(risk, dim=0, prepend=risk[:1]).clamp(-0.25, 0.25)
    return (torch.exp(-risk) - recovery).clamp(0, 1)


def contacts(m, d):
    """Sample solved shoe/ground contacts before replacing MuJoCo's constraint data."""
    result = np.zeros((2, 4))
    wrench = np.empty(6)
    for j in range(d.ncon):
        c = d.contact[j]
        ids = m.geom_bodyid[c.geom]
        if 0 not in ids:
            continue
        body = int(max(ids))
        if body not in (44, 45, 52, 53):
            continue
        mj.mj_contactForce(m, d, j, wrench)
        f = (wrench[:3] @ c.frame.reshape(3, 3)) * (1 if ids[0] == 0 else -1)
        if f[2] <= 0:
            continue
        side = int(body > 45)
        result[side, 0] += f[2]
        result[side, 1] += c.pos[0] * f[2]
        # Heel and toe contacts distinguished in the foot's local coordinates.
        foot = 44 + side * 8
        local = (c.pos - d.xpos[foot]) @ d.xmat[foot].reshape(3, 3)
        result[side, 2] += float(local[0] < 0.035)
        result[side, 3] += float(local[0] > 0.095)
    return result


def diagnostics(raw, cmd, trace):
    pos = raw[0][1:]
    upright = (pos[:, :, 0, 2] > 0.6).int().cumprod(0).bool()
    speed = torch.as_tensor(cmd[:, :, 1], device=pos.device)
    mask = upright.clone()
    mask[:40] = False
    match = pose_match(pos, speed)
    target = speed * (
        (torch.arange(len(speed), device=pos.device)[:, None] - 9) / 47
    ).clamp(0, 1)
    tracking = torch.exp(-0.7 * (raw[2][1:, :, 0, 0] - target).square())

    def avg(x, valid):
        return float((x * valid).sum() / valid.sum().clamp_min(1))

    valid = upright.cpu().numpy()
    support = np.array(trace["contacts"])
    vertical = support[:, :, :, 0]
    grounded = (vertical > 10) & valid[:, :, None]
    touchdown = grounded & ~np.roll(grounded, 1, axis=0)
    touchdown[0] = False
    landing = np.argwhere(touchdown)
    counts = []
    lengths = []
    last = {}
    hip = pos[:, :, 0, 0].cpu().numpy()
    for t, b, foot in landing:
        j = t
        while j < len(valid) and grounded[j, b, foot]:
            j += 1
        if j < len(valid) and valid[j, b]:
            counts.append(j - t)
        if (b, foot) in last:
            lengths.append(hip[t, b] - last[b, foot])
        last[b, foot] = hip[t, b]

    def mean(x):
        return float(np.mean(x)) if len(x) else None

    offset = np.array(trace["com"])[:, :, None] - support[:, :, :, 1] / np.maximum(
        1e-6, vertical
    )
    return {
        "pose_match": avg(match, mask),
        "tracking": avg(tracking, upright),
        "peak_vertical_n": float((vertical.sum(-1) * valid).max()),
        "stance_ms": mean(np.asarray(counts) * 1000 / 30),
        "stride_m": mean(lengths),
        "cadence_hz": float(touchdown.sum() * 30 / max(1, valid.sum())),
        "heel_samples": int(((support[..., 2] > 0) & grounded).sum()),
        "toe_samples": int(((support[..., 3] > 0) & grounded).sum()),
        "support_gap_m": mean(np.abs(offset[grounded])),
        "peak_pitch_momentum": float((np.abs(trace["momentum"]) * valid).max()),
    }


class Measurements:
    """Use the last solved physics substep at each 30 Hz control tick."""

    def __init__(self):
        self.data = {"contacts": [], "com": [], "momentum": []}

    def sample(self, b):
        for d in b.ds:
            mj.mj_subtreeVel(b.m, d)
        self.data["contacts"].append([b.support[id(d)] for d in b.ds])
        self.data["com"].append([d.subtree_com[1, 0] for d in b.ds])
        self.data["momentum"].append([d.subtree_angmom[1, 1] for d in b.ds])
