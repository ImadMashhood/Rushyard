"""Offline key cleanup for selected, identifiable film subjects. No model training."""

import json
import runpy

import numpy as np
import refs
import torch as t
from audit import projection
from build import HERE, base, rest, sample, solve

t.set_num_threads(1)
channels = [
    "lean",
    "side",
    "twist",
    "yaw",
    "lt",
    "lk",
    "ls",
    "rt",
    "rk",
    "rs",
    "la",
    "le",
    "lw",
    "lh",
    "ra",
    "re",
    "rw",
    "rh",
]
# Continuous camera direction from film, in degrees. No fits on mixed-subject tracks.
views = {
    "RC06": 10,
    "SE03": 10,
    "TH01": 63,
    "TH17": 65,
    "RC19": -80,
    "SE01": -74,
    "DR02": -8,
    "RU03": -68,
    "MV28": -20,
    "PD06": -92,
}


def seed(name, clips, time):
    pose = sample(clips[name]["actors"][0], time)
    if name == "SE03":
        # Same receiver, three frames further on in the same play.
        follow = sample(clips["RC06"]["actors"][0], time + 0.10)
        for k in channels + ["z", "lf", "rf", "nod", "look"]:
            pose[k] = follow[k]
        pose["x"] = (time - 0.13) * 6.38
    if name == "MV28":
        # 540–556 crosses the loop boundary twice.
        cycle = sample(clips["MV05"]["actors"][0], ((time / 0.4 * 16 - 2) % 12) / 30)
        for k in channels + ["z", "lf", "rf", "nod", "look"]:
            pose[k] = cycle[k]
        pose["x"] = time * 8.0
    if name == "DR02":
        # Far leg is trailing, torso tips progressively forward on the miss.
        for k in "tksf":
            pose["l" + k], pose["r" + k] = pose["r" + k], pose["l" + k]
        pose["lean"] = np.interp(
            time, [0, 0.28, 0.38, 0.58, 0.68], [12, 17, 25, 52, 54]
        )
        pose["nod"] = -pose["lean"] * 0.55
        pose["x"] = (time - 0.32) * 6.95
    if name == "SE01":
        pose["x"] = (time - 0.16) * 3.15
    if name == "RU03":
        pose["z"] = np.interp(
            time, [0, 0.12, 0.26, 0.42, 0.58], [0.91, 0.84, 0.86, 0.76, 0.8]
        )
        pose["side"] = np.interp(time, [0, 0.29, 0.58], [0, 21, 24])
    return pose


def rot(axis, a):
    v, w = t.cos(a), t.sin(a)
    z = t.zeros_like(a)
    o = z + 1
    return t.stack(
        {
            "x": [o, z, z, z, v, -w, z, w, v],
            "y": [v, z, w, z, o, z, -w, z, v],
            "z": [v, -w, z, w, v, z, z, z, o],
        }[axis],
        -1,
    ).reshape(-1, 3, 3)


def rig(angles):
    p = dict(zip(channels, angles.T))
    face = rot("z", -p["yaw"])

    def spine(f):
        return (
            face
            @ rot("z", -p["twist"] * f)
            @ rot("x", p["side"] * f)
            @ rot("y", p["lean"] * f)
        )

    offsets = t.tensor(rest @ base.T, dtype=angles.dtype)
    root = spine(0.2)
    upper = spine(1)
    chest = root @ offsets[11] + spine(0.68) @ offsets[12]
    joints = [None] * 12
    for i, s in enumerate("lr"):
        sign = 2 * i - 1

        def bone(a, b, L, sign=sign):
            return (face @ rot("y", -a) @ rot("x", sign * b))[:, :, 2] * (-L)

        arm = 17 + 20 * i
        leg = 3 + 4 * i
        joints[i] = chest + upper @ (offsets[arm - 1] + offsets[arm])
        joints[2 + i] = joints[i] + bone(
            p[s + "a"], p[s + "w"], np.linalg.norm(rest[arm + 1])
        )
        joints[4 + i] = joints[2 + i] + bone(
            p[s + "a"] + p[s + "e"],
            p[s + "h"],
            np.linalg.norm(rest[arm + 2] + rest[arm + 3]),
        )
        joints[6 + i] = root @ offsets[leg]
        joints[8 + i] = joints[6 + i] + bone(
            p[s + "t"], p[s + "s"], np.linalg.norm(rest[leg + 1])
        )
        joints[10 + i] = joints[8 + i] + bone(
            p[s + "t"] - p[s + "k"], p[s + "s"] * 0.45, np.linalg.norm(rest[leg + 2])
        )
    return t.stack(joints, 1) * t.tensor([1.0, -1.0, 1.0])


def fit(name, clips):
    c = clips[name]
    track = refs.reftrack(c["ref"])
    seq = np.array(
        [
            [p or [np.nan, np.nan] for p in f[0][5:17]] if f else [[np.nan] * 2] * 12
            for f in track
        ]
    )
    centered = seq - seq[:, 6:8].mean(1, keepdims=True)
    scale = np.nanmedian(np.linalg.norm(centered[:, :2].mean(1), axis=1))
    measured = t.tensor(centered / scale, dtype=t.double)
    ok = measured[:, :, 0].isfinite()
    time = np.arange(round(c["actors"][0][-1][0] * 60) + 1) / 60
    idx = np.rint(np.linspace(0, len(time) - 1, len(track))).astype(int)
    pose = seed(name, clips, time)
    original = t.tensor(np.radians(np.stack([pose[k] for k in channels], axis=1)))
    basepos = rig(original)
    angles = original.clone().requires_grad_()
    az = t.tensor(np.deg2rad(float(views[name])), requires_grad=True)
    opt = t.optim.LBFGS(
        [angles, az], max_iter=160, history_size=15, line_search_fn="strong_wolfe"
    )
    bounds = t.deg2rad(
        t.tensor(
            [22, 20, 38, 31, 45, 52, 18, 45, 52, 18, 58, 60, 32, 40, 58, 60, 32, 40]
        )
    )
    # Keep the throw release and cradle physically meaningful when wrists disappear.
    event = t.tensor(time - c["event"])
    hand_mask = (
        (event.abs() < 0.075)
        if name in ("RC06", "SE03", "SE01", "RC19", "PD06")
        else t.zeros(len(time), dtype=t.bool)
    )

    def objective():
        opt.zero_grad()
        xyz = rig(angles)
        v = xyz[idx] - xyz[idx, 6:8].mean(1, keepdim=True)
        proj = t.stack([az.cos() * v[:, :, 0] - az.sin() * v[:, :, 1], -v[:, :, 2]], -1)
        divisor = t.linalg.norm(proj[:, :2].mean(1), dim=-1).mean().clamp_min(0.32)
        err = ((proj / divisor)[ok] - measured[ok]).square().sum(-1)
        # Robustly downweight mislabeled or occluded points.
        loss = (0.32 * (t.sqrt(1 + err / 0.16) - 1)).sum()
        delta = (angles - original) / bounds
        loss += (
            0.005 * delta.square().sum() + 0.16 * t.relu(delta.abs() - 1).square().sum()
        )
        smooth = 0.62 if name in ("TH17", "MV28", "PD06") else 1.7
        loss += (
            0.025 * angles.diff(dim=0).square().sum()
            + smooth * angles.diff(n=2, dim=0).square().sum()
        )
        loss += 0.2 * (az - np.deg2rad(views[name])).square()
        knees = angles[:, [5, 8, 11, 15]]
        loss += (
            2 * (t.relu(0.07 - knees).square() + t.relu(knees - 2.58).square()).sum()
        )
        loss += 0.03 * (xyz - basepos).square().sum()
        loss += (0.28 if name in ("TH17", "MV28", "PD06") else 1.15) * xyz.diff(
            n=2, dim=0
        ).square().sum()
        # Keep the contact leg close to full extension when the hips travel high.
        hip = t.tensor(pose["z"])
        if name not in ("RC19", "PD06"):
            floor = hip + xyz[:, 10:12, 2].amin(dim=1) - 0.082
            loss += 0.6 * t.relu(floor - 0.105).square().sum()
        spread = t.linalg.norm(xyz[:, 4] - xyz[:, 5], dim=1)
        loss += 2.4 * (spread[hand_mask] - 0.175).square().sum()
        loss += 0.75 * t.relu(0.105 - spread).square().sum()
        if name.startswith("TH"):
            if name == "TH01":
                loss += 1.8 * (spread[event < -0.31] - 0.21).square().sum()
            loss += (
                1.4
                * (xyz[event.abs() < 0.05, 5] - basepos[event.abs() < 0.05, 5])
                .square()
                .sum()
            )
            # Football clears the helmet and the cocked wrist stays out of the ear pad.
            arm = xyz[:, 5] - xyz[:, :2].mean(1)
            rise = t.exp(-((event + 0.032) / 0.073).square())
            loss += 5 * t.relu(0.48 * rise - arm[:, 2]).square().mul(rise).sum()
            loss += 3 * t.relu(arm[:, 1] + 0.29).square().mul(rise).sum()
        if name == "RU03":
            loss += 1.5 * (spread - 0.195).square().sum()
            loss += 0.65 * (xyz[:, 5] - basepos[:, 5]).square().sum()
            loss += 0.38 * (xyz[:, 10:12, 0] - basepos[:, 10:12, 0]).square().sum()
        if name in ("DR02", "RU03", "SE01"):
            # Plant, swing, plant. Stabilize the support foot in depth, too.
            feet = (
                xyz[:, 10:12, :]
                + t.tensor(np.stack([pose["x"], pose["y"], pose["z"]], axis=-1))[
                    :, None
                ]
            )
            land = {
                "DR02": [(1, 0.04, 0.135), (0, 0.24, 0.325), (1, 0.54, 0.68)],
                "SE01": [(0, 0.13, 0.27), (1, 0.47, 0.59)],
                "RU03": [(0, 0.055, 0.17), (1, 0.245, 0.37), (0, 0.51, 0.58)],
            }
            for leg, a, b in land[name]:
                plant = feet[t.tensor((time >= a) & (time <= b)), leg]
                loss += (
                    2 * (plant - plant.mean(0)).square().sum()
                    + 0.65 * (plant[:, 2] - 0.10).square().sum()
                )
            if name == "DR02":
                loss += (
                    0.4
                    * t.relu(0.20 - feet[t.tensor((time > 0.38) & (time < 0.49)), 1, 2])
                    .square()
                    .sum()
                )
        if name == "DR02":
            loss += 2.6 * (spread[event.abs() < 0.075] - 0.21).square().sum()
        # Avoid legs passing through one another.
        side = t.stack(
            [angles[:, 3].sin().neg(), angles[:, 3].cos(), t.zeros_like(angles[:, 3])],
            -1,
        )
        for k in [8, 10]:
            gap = ((xyz[:, k] - xyz[:, k + 1]) * side).sum(-1)
            loss += 3 * t.relu(0.10 - gap).square().sum()
        loss.backward()
        return loss

    opt.step(objective)
    edits = dict(zip(channels, np.degrees(angles.detach().numpy()).T))
    pose.update(edits)
    keys = [
        (float(s), {k: round(float(x[i]), 5) for k, x in pose.items()})
        for i, s in enumerate(time)
    ]
    print(
        name,
        round(float(az.detach().rad2deg()), 2),
        projection(solve(keys, time)[1], track)[0],
        flush=True,
    )
    return keys


if __name__ == "__main__":
    refs.extract()
    clips = {}
    for group in HERE.glob("groups/*.py"):
        clips.update(runpy.run_path(str(group))["CLIPS"])
    curves = {name: fit(name, clips) for name in views}
    (HERE / "refined.json").write_text(json.dumps(curves, separators=(",", ":")))
