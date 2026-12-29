"""Offline legacy comparison of CMU tracks. Not used in training."""

import json
from functools import lru_cache

import numpy as np
from scipy.spatial.distance import cdist

from skill_drawings import OUT, heels

# Same 23 rig landmarks as the motion replay, plus the two estimated rear shoe points.
JOINTS = [
    0,
    3,
    6,
    9,
    12,
    13,
    16,
    19,
    22,
    23,
    26,
    29,
    32,
    33,
    36,
    39,
    40,
    43,
    44,
    47,
    48,
    51,
    52,
]
MIRROR = [
    0,
    1,
    2,
    3,
    4,
    5,
    6,
    11,
    12,
    13,
    14,
    7,
    8,
    9,
    10,
    19,
    20,
    21,
    22,
    15,
    16,
    17,
    18,
    24,
    23,
]
FROM = [0, 3, 8, 9, 12, 13, 15, 16, 17, 19, 20, 21]
TO = [3, 6, 9, 10, 13, 14, 16, 17, 18, 20, 21, 22]
# Trunk, arms, legs and foot clearance. Do not reward upper-body mimicry
# of an unrelated ball sport when the capture is only a footwork reference.
WEIGHTS = {
    "lower": (1, 0, 2, 2),
    "arms": (0.6, 2, 0, 0),
    "balance": (2, 0.4, 1, 1),
    "brace": (2, 1.6, 0.65, 0.5),
}


def unit(x):
    return x / np.maximum(np.linalg.norm(x, axis=-1, keepdims=True), 1.0e-6)


def features(x, focus):
    side = unit((x[..., 19, :] - x[..., 15, :])[..., :2])
    v = unit(x[..., TO, :] - x[..., FROM, :])
    sx, sy = side[..., 0, None], side[..., 1, None]
    relative = np.stack(
        [v[..., 0] * sy - v[..., 1] * sx, v[..., 0] * sx + v[..., 1] * sy, v[..., 2]],
        -1,
    )
    trunk, arms, legs, shoes = WEIGHTS[focus]
    weights = np.array([trunk] * 2 + [arms] * 4 + [legs] * 6)
    dirs = relative * np.sqrt(weights[:, None])
    feet = (x[..., [23, 18, 24, 22], 2] / 0.18).clip(0, 1)
    f = np.concatenate(
        [dirs.reshape(*dirs.shape[:-2], -1), feet * np.sqrt(shoes)], -1
    ) / np.sqrt(weights.sum() + 4 * shoes)
    # 200 ms windows include the approach and follow-through in the same order.
    return np.concatenate([f[:-6], f[3:-3], f[6:]], axis=-1) / np.sqrt(3)


@lru_cache(maxsize=18)
def reference(name):
    meta = next(
        x for x in json.loads((OUT / "index.json").read_text()) if x["name"] == name
    )
    with np.load(OUT / "skeletons.npz", allow_pickle=False) as db:
        track = db[name][:, 0]
    if len(track) != meta["count"] or not np.isfinite(track).all():
        raise ValueError(name)
    reflected = track[:, MIRROR] * np.array([1, -1, 1])
    return meta, np.concatenate(
        [features(x, meta["focus"]) for x in [track, reflected]]
    )


def match(name, points, start):
    meta, ref = reference(name)
    f = features(points, meta["focus"])
    distance = (
        cdist(f.reshape(-1, f.shape[-1]), ref, "sqeuclidean")
        .min(1)
        .reshape(f.shape[:2])
    )
    # Each lane follows its own contact instant. Falls get no pose credit.
    t = np.arange(3, len(points) - 3)[:, None]
    center = np.asarray(start)[None, :]
    weight = np.exp(-0.5 * ((t - center) / 24.0) ** 2)
    upright = np.cumprod(points[:, :, 0, 2] > 0.6, 0)[3:-3]
    return (np.exp(-3.5 * distance) * upright * weight).sum(0) / weight.sum(0)


def score(arena, pos):
    x = heels(pos[:, :, arena.control, JOINTS])
    if arena.gen == 8 and arena.others:
        center = np.where(arena.impact < 150, arena.impact + 6, 65)
    else:
        center = np.full(
            arena.n,
            {"Cut": 52, "Juke": 63, "Pivot": 60, "Absorb": 52, "Protect": 52}.get(
                arena.name, 75
            ),
        )
    return match(arena.name, x, center)
