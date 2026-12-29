"""Small, offline contact corrections on the authored takes, in Unreal axes."""

import json
from pathlib import Path

import numpy as np
from scipy.linalg import solveh_banded
from scipy.ndimage import gaussian_filter1d as blur

refined = json.loads(Path(__file__).with_name("refined.json").read_text())
protect = set(refined) | {"MV05"}


def spans(on):
    return np.flatnonzero(np.diff(np.r_[False, on, False].astype(int))).reshape(-1, 2)


def softlimit(vec, limit):
    return vec * np.minimum(
        1, limit / np.linalg.norm(vec, axis=-1, keepdims=True).clip(1e-8)
    )


def separate(actors):
    # Only move the two roots when contact envelopes intersect. No steering
    # toward a defender, or enforced contact on a miss. Preserve pair midpoint.
    centers = [a[1][:, [2, 12, 15, 17, 37]] * [1, -1, 1] for a in actors]
    radii = np.array([0.145, 0.156, 0.143, 0.096, 0.096])
    size = radii[:, None] + radii[None, :]
    delta = np.zeros((len(actors), len(centers[0]), 2))
    for step in range(6):
        move = np.zeros_like(delta)
        for i, c in enumerate(centers):
            for j, d in enumerate(centers[:i]):
                diff = c[:, :, None, :] - d[:, None, :, :]
                diff[..., :2] += (delta[i] - delta[j])[:, None, None, :]
                gap = size - np.linalg.norm(diff, axis=-1)
                ix = np.arange(len(c))
                a, b = np.unravel_index(gap.reshape(len(c), -1).argmax(1), size.shape)
                vec = diff[ix, a, b, :2]
                length = np.linalg.norm(vec, axis=1, keepdims=True)
                push = (
                    0.45
                    * vec
                    / length.clip(0.03)
                    * np.maximum(gap[ix, a, b, None] + 0.004, 0)
                )
                move[i] += push
                move[j] -= push
        if np.max(abs(move)) < 0.0003:
            break
        delta = softlimit(delta + blur(move, 2.1, axis=1), 0.125)
    # Give the helmet its own clearance pass, so a shoulder correction
    # cannot introduce a new head intersection on a neighbouring frame.
    for step in range(5):
        move = np.zeros_like(delta)
        for i, c in enumerate(centers):
            for j, d in enumerate(centers[:i]):
                gap = c[:, 2] - d[:, 2]
                gap[:, :2] += delta[i] - delta[j]
                normal = gap[:, :2] / np.linalg.norm(
                    gap[:, :2], axis=1, keepdims=True
                ).clip(0.002)
                push = (
                    0.6
                    * normal
                    * np.maximum(0.282 - np.linalg.norm(gap, axis=1, keepdims=True), 0)
                )
                move[i] += push
                move[j] -= push
        if np.max(abs(move)) < 0.0002:
            break
        delta = softlimit(delta + blur(move, 1.2, axis=1), 0.14)
    return delta


def pose_filter(p, name):
    if name in protect:
        return
    for key, val in p.items():
        # A little follow-through where the arms reverse. Keep root distance
        # and endpoint values, even on short cuts and impacts.
        if key in ("x", "y"):
            continue
        sig = (
            1.03
            if key in ("la", "le", "ra", "re", "lw", "rw", "lh", "rh", "nod", "look")
            else 0.86
        )
        extension = np.r_[
            2 * val[0] - val[1:6][::-1], val, 2 * val[-1] - val[-6:-1][::-1]
        ]
        n = min(len(val) - 1, 5)
        p[key] = blur(extension, sig)[n : n + len(val)]


def support(xyz, floor, name):
    # Replace the hard ground clamp near load transfer with a smooth
    # supporting envelope. Root height can never penetrate the surface.
    if name == "MV05":
        return
    if name in {"TH01", "TH17", "SE01", "RU03", "RC06", "SE03", "DR02", "MV28"}:
        # The moving feet are now constrained by the film. Re-establish
        # the original plant and flight timing in the vertical root curve.
        clearance = {"TH01": 0, "TH17": 0, "SE01": 0.025, "RU03": 0.035}.get(
            name, 0.082
        )
        xyz[:, :, 2] -= np.maximum(floor - clearance, 0)[:, None]
    height = xyz[:, 2, 2]
    smooth = blur(height, 1.25, mode="nearest")
    xyz[:, :, 2] += (np.maximum(smooth, height) - height)[:, None]


def stabilize(foot, weight):
    # Least squares lock. Penalize sole drift while loaded and abrupt
    # changes of correction at toe-off. Use a band solve, linear in frames.
    n = len(foot)
    w = weight * 150
    main = np.ones(n) + np.r_[w, 0] + np.r_[0, w]
    low = -w
    high = np.full(n - 2, 6.0)
    main[:-2] += high
    main[1:-1] += 4 * high
    main[2:] += high
    low[:-1] -= 2 * high
    low[1:] -= 2 * high
    bands = np.stack((main, np.r_[low, 0], np.r_[high, 0, 0]))
    vel = w[:, None] * np.diff(foot, axis=0)
    rhs = np.zeros_like(foot)
    rhs[:-1] += vel
    rhs[1:] -= vel
    return solveh_banded(bands, rhs, lower=True, check_finite=False)


def cleats(xyz, p, name):
    targets = xyz[:, [5, 9]].copy()
    n = len(xyz)
    heel = targets[:, :, 2] - 0.082
    toe = xyz[:, [6, 10], 2] - 0.046
    gap = np.minimum(heel, toe)
    upright = (
        (xyz[:, 2, 2] > 0.54) & (np.abs(p["fall"]) < 38) & (np.abs(p["roll"]) < 38)
    )
    # Find long glides with both feet dragged by the root. Recovery steps
    # are only added where the source keys give no convincing weight shift.
    root = xyz[:, 2, :2]
    velocity = blur(np.gradient(root, axis=0), 1.5, axis=0)
    speed = np.linalg.norm(velocity, axis=1) * 60
    active = upright & (xyz[:, 2, 2] < 1.04) & (speed > 1.05) & (gap.min(1) < 0.08)
    lift = np.zeros_like(gap)
    if name not in protect:
        for a, b in spans(active):
            if b - a < 9 or speed[a:b].sum() < 32:
                continue
            local = targets[a:b, :, :2]
            slipping = gap[a:b] < 0.04
            dist = np.linalg.norm(np.diff(local, axis=0), axis=2)
            if (dist * slipping[:-1] * slipping[1:]).sum() < 0.42:
                continue
            # Choose an alternating stance phase based on the original
            # ankle heights and fore-aft separation, keeping the lead leg.
            rate = np.clip(2.25 + speed[a:b] * 0.40, 2.55, 4.6) / 60
            phase = np.cumsum(rate) * np.pi
            travel = velocity[a:b] / np.linalg.norm(
                velocity[a:b], axis=1, keepdims=True
            ).clip(0.005)
            forward = np.sum((local[:, 0] - local[:, 1]) * travel, axis=1)
            carry = gap[a:b, 0] - gap[a:b, 1]
            phi = np.angle(np.sum((carry - 0.4j * forward) * np.exp(-1j * phase)))
            swing = np.cos(phase + phi)
            ramp = np.minimum(
                1.0, np.minimum(np.arange(1, b - a + 1), np.arange(b - a, 0, -1)) / 3.0
            )
            if a == 0:
                ramp[:3] = 1
            if b == n:
                ramp[-3:] = 1
            lifts = np.stack([swing, -swing], axis=1)
            lift[a:b] = (
                np.maximum(0, lifts)
                * ramp[:, None]
                * np.clip(0.04 + 0.023 * speed[a:b, None], 0.055, 0.15)
            )
    for i in range(2):
        shoe = targets[:, i]
        loaded = (
            1 - np.clip((np.maximum(gap[:, i], lift[:, i]) - 0.009) / 0.055, 0, 1)
        ) * upright
        w = np.minimum(loaded[1:], loaded[:-1]) ** 2
        if not w.any():
            continue
        toe_weight = np.clip(0.5 + (heel[:, i] - toe[:, i]) * 9, 0, 1)
        sole = shoe[:, :2] + (xyz[:, 6 + i * 4, :2] - shoe[:, :2]) * toe_weight[:, None]
        shift = stabilize(sole, w)
        limit = 0.055 if name in protect else 0.225
        shoe[:, :2] += softlimit(shift, limit)
        ledge = np.maximum(lift[:, i] - gap[:, i], 0) - gap[:, i] * loaded
        shoe[:, 2] += np.maximum(-gap[:, i], blur(ledge, 1.15, mode="nearest"))
    return targets


def bend_leg(knee, hip, shoe, target, a, b, face):
    d = target - hip
    # If unreachable, pull the foot horizontally toward the hip first.
    max_radius = np.sqrt(np.maximum(0, (a + b - 0.002) ** 2 - d[:, 2:3] ** 2))
    d[:, :2] = softlimit(d[:, :2], max_radius)
    length = np.linalg.norm(d, axis=1, keepdims=True).clip(1e-6)
    axis = d / length
    length = length.clip(abs(a - b) + 1e-5, a + b - 1e-5)
    mid = (length**2 + a * a - b * b) / (2 * length)
    # Preserve the original bend plane. Recomputing from a shifted ankle
    # makes a nearly straight knee flip sideways during a hard plant.
    old = shoe - hip
    old /= np.linalg.norm(old, axis=1, keepdims=True).clip(1e-8)
    side = knee - hip
    side -= np.sum(side * old, axis=1, keepdims=True) * old
    weak = np.clip((0.078 - np.linalg.norm(side, axis=1, keepdims=True)) / 0.078, 0, 1)
    side += weak * face[:, :, 0] * 0.12
    side -= np.sum(side * axis, axis=1, keepdims=True) * axis
    bend = side / np.linalg.norm(side, axis=1, keepdims=True).clip(1e-8)
    new = hip + mid * axis + np.sqrt(np.maximum(a * a - mid * mid, 0)) * bend
    return new, hip + axis * length


def smooth_chain(hip, knee, shoe, new, target, name):
    # Smooth the two directions independently, then restore the exact link lengths.
    def link(original, modified):
        length = np.linalg.norm(original, axis=-1, keepdims=True)
        sig = 1.12 if name in protect else 1.42
        edge = np.concatenate(
            [
                2 * modified[:1] - modified[1:7][::-1],
                modified,
                2 * modified[-1:] - modified[-7:-1][::-1],
            ]
        )
        n = min(len(original) - 1, 6)
        avg = blur(edge, sig, axis=0)[n : n + len(original)]
        return avg * length / np.linalg.norm(avg, axis=-1, keepdims=True).clip(1e-6)

    upper = link(knee - hip, new - hip)
    lower = link(shoe - knee, target - new)
    return hip + upper, hip + upper + lower


# Defender glove targets in carrier space, with different hand offsets for
# square wraps, near-side hip tackles and low thigh holds. Authored in metres.
holds = {
    "TK01": [(0.105, -0.20, 0.30), (0.08, 0.215, 0.255)],
    "TK02": [(0.29, 0.045, 0.005), (-0.12, 0.08, -0.02)],
    "TK03": [(0.285, 0.10, 0.17), (-0.07, 0.095, 0.16)],
    "TK04": [(0.07, 0.18, 0.16), (0.06, -0.185, 0.17)],
    "TK05": [(0.23, 0.09, -0.18), (-0.09, 0.06, -0.185)],
}


def wrap_arms(name, carrier, event, time, xyz, world, swing):
    blend = np.clip((time - event + 0.115) / 0.16, 0, 1)
    blend = (blend**2 * (3 - 2 * blend))[:, None]
    for j, offset in zip((17, 37), holds[name]):
        shoulder, elbow, wrist = (xyz[:, b].copy() for b in (j, j + 1, j + 3))
        goal = (carrier[:, 2] + offset) * [1, -1, 1]
        d = (goal - wrist) * blend + wrist - shoulder

        def norm(v):
            return np.linalg.norm(v, axis=1, keepdims=True).clip(1e-7)

        a, b = norm(elbow - shoulder), norm(wrist - elbow)
        axis = d / norm(d)
        length = np.clip(norm(d), 0.135, a + b - 0.008)
        along = (length**2 + a * a - b * b) / (2 * length)
        pole = elbow - shoulder
        pole -= axis * (pole * axis).sum(1, keepdims=True)
        pole = blur(pole, 1.5, axis=0)
        pole -= axis * (pole * axis).sum(1, keepdims=True)
        mid = (
            shoulder
            + along * axis
            + np.sqrt(np.maximum(0, a * a - along * along)) * pole / norm(pole)
        )
        end = shoulder + length * axis
        upper = swing(elbow - shoulder, mid - shoulder)
        lower = swing(wrist - elbow, end - mid)
        world[:, j] = upper @ world[:, j]
        world[:, j + 1 : j + 19] = lower[:, None] @ world[:, j + 1 : j + 19]
        xyz[:, j + 1] = mid
        xyz[:, j + 2 : j + 19] = mid[:, None] + (
            xyz[:, j + 2 : j + 19] - elbow[:, None]
        ) @ lower.transpose(0, 2, 1)
