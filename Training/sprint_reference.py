"""Offline SOMA teacher targets. Only side-view training measurements enter the fit."""

import csv
import json
from pathlib import Path

import numpy as np
from scipy.spatial.transform import Rotation

from physics import FIELD

DEV = Path(__file__).resolve().parents[1] / "art/MotionLab/Benchmark/Development"
OFFSETS = np.array([1, 2, 5, 7, 12, 18, 25])


def measured_stride():
    with (DEV / "projection.csv").open() as f:
        rows = list(csv.DictReader(f))
    seconds = json.loads((DEV / "result.json").read_text())["coverage"][
        "median_stride_seconds"
    ]
    tracks = {}
    for joint in {row["joint"] for row in rows}:
        tracks[joint] = np.array(
            [
                [float(row[k]) for k in ("phase", "reference_x", "reference_z")]
                for row in rows
                if row["joint"] == joint
            ]
        )
    return seconds, tracks


def retarget(speeds, steps):
    """Build a launch and cyclic fast run for each lane. Preserve 3D segment lengths.

    Interpolate cadence toward the measured sprint median. Phase .075 is when
    the ankle crosses behind the hip (seed tick ~80 for the right foot).
    Use the projected thigh, shin and arm directions as partial corrections.
    """
    seconds, tracks = measured_stride()
    with np.load(FIELD / "seed.npz") as data:
        j = data["length_starts"][1]
        pos, quat = [data[key][j : j + 110] for key in ("gts", "grs")]
    delta = pos[86, 0] - pos[64, 0]
    delta[2] = 0
    speeds = np.asarray(speeds)[:, None]
    tick = np.arange(steps + OFFSETS.max() + 2)
    # Partial interpolation for intermediate running speeds, not full dash cadence.
    mix = np.clip((speeds - 2.75) / (8 - 2.75), 0, 1)
    rate = 1 + mix * (22 / (30 * seconds) - 1)
    time = tick + (rate - 1) * np.maximum(tick - 12, 0)
    cycle = np.maximum(0, (time.astype(int) - 64) // 22)
    idx = time.astype(int) - cycle * 22
    alpha = (time % 1)[..., None, None]
    p = pos[idx] + alpha * (pos[idx + 1] - pos[idx]) + cycle[..., None, None] * delta
    a, b = quat[idx], quat[idx + 1]
    b = np.where((a * b).sum(-1, keepdims=True) < 0, -b, b)
    q = a + alpha * (b - a)
    q /= np.linalg.norm(q, axis=-1, keepdims=True)
    p[..., 0] += (speeds / (2.75 * rate) - 1)[..., None] * (
        p[:, :, 0:1, 0] - p[:, :1, 0:1, 0]
    )
    phase = (time - 80) / 22 + 0.075 + 0.5  # left leg
    weight = mix * np.clip((time - 24) / 32, 0, 1)

    def direction(start, end):
        a, b = tracks[start], tracks[end]
        x, z = (b[:, 1:] - a[:, 1:]).T
        return np.arctan2(
            np.interp(phase, a[:, 0], x, period=1),
            np.interp(phase, a[:, 0], -z, period=1),
        )

    for side, arm, leg in [("right_", 22, 39), ("left_", 32, 47)]:
        for start, end, last, proximal, distal in [
            (arm, arm + 1, arm + 4, "shoulder", "elbow"),
            (arm + 1, arm + 4, arm + 4, "elbow", "wrist"),
            (leg, leg + 1, leg + 5, "hip", "knee"),
            (leg + 1, leg + 4, leg + 5, "knee", "ankle"),
        ]:
            v = p[:, :, end] - p[:, :, start]
            diff = np.arctan2(v[..., 0], -v[..., 2]) - direction(
                side + proximal, side + distal
            )
            angle = weight * np.clip((diff + np.pi) % (2 * np.pi) - np.pi, -1, 1)
            # Rotate the subtree as a unit, including coincident intermediate links.
            points = p[:, :, start : last + 1]
            x, y, z = (points - points[:, :, :1]).transpose(3, 0, 1, 2)
            c, s = np.cos(angle)[..., None], np.sin(angle)[..., None]
            points[...] = points[:, :, :1] + np.stack(
                [c * x + s * z, y, c * z - s * x], -1
            )
            rot = q[:, :, start : last + 1]
            x, y, z, w = rot.copy().transpose(3, 0, 1, 2)
            c, s = np.cos(angle / 2)[..., None], np.sin(angle / 2)[..., None]
            rot[...] = np.stack(
                [x * c + z * s, y * c + w * s, z * c - x * s, w * c - y * s], -1
            )

    v = np.gradient(p, 1 / 30, axis=1)

    def rotation(x):
        return Rotation.from_quat(x.reshape(-1, 4))

    n = q.shape[2]
    w = (rotation(q[:, 1:]) * rotation(q[:, :-1]).inv()).as_rotvec().reshape(
        len(q), -1, n, 3
    ) * 30
    w = np.concatenate([w, w[:, -1:]], axis=1)
    return tuple(np.ascontiguousarray(x, dtype="f") for x in (p, q, v, w))
