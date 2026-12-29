"""Compile the keyed performances onto SK_AthletePro at 60Hz. All author data in metres."""

import json, csv, io, zipfile, runpy, os, re, argparse
from pathlib import Path
import numpy as np
from scipy.interpolate import PchipInterpolator
import polish
from scipy.spatial.transform import Rotation

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
OUT = ROOT / "AnimationLibrary/hand"
REG = json.loads((ROOT / "art/MotionLab/registry.json").read_text())
INDEX = {m["id"]: m for m in REG["motions"]}
with zipfile.ZipFile(OUT.parent / "curves/01.zip") as f:
    rows = list(
        csv.DictReader(
            io.StringIO(f.read("RY_01_SPRINT_Lead01.csv").decode("utf-8-sig"))
        )
    )[:56]
bones = [r["bone"] for r in rows]
parents = [int(r["parent"]) for r in rows]
rest = np.array([[float(r[k]) for k in "xyz"] for r in rows]) / 100
assert len(bones) == 56
defaults = {k: 0.0 for k in "x y z yaw lean side twist look nod fall roll".split()}
defaults["z"] = 0.91
for s in "lr":
    defaults.update(
        {s + k: v for k, v in dict(t=13, k=26, s=0, f=0, a=0, e=22, w=0, h=0).items()}
    )


def rot(axis, values):
    return Rotation.from_euler(
        axis, values if np.isscalar(values) else values[:, None], degrees=True
    ).as_matrix()


X = lambda a: rot("x", a)
Y = lambda a: rot("y", a)
Z = lambda a: rot("z", a)
base = X(-90)


def swing(a, b):
    # Rotate a to b about their shared normal. Preserve twist around the limb.
    a = a / np.linalg.norm(a, axis=-1, keepdims=True)
    b = b / np.linalg.norm(b, axis=-1, keepdims=True)
    n = np.cross(a, b)
    c = np.sum(a * b, axis=-1)
    vec = (
        np.arctan2(np.linalg.norm(n, axis=1), c)[:, None]
        * n
        / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1.0e-8)
    )
    return Rotation.from_rotvec(vec).as_matrix()


def sample(keys, time):
    ts = np.array([k[0] for k in keys])
    assert len(ts) >= 2 and ts[0] == 0 and np.all(np.diff(ts) > 0), ts
    unknown = set().union(*(p.keys() for t, p in keys)) - set(defaults)
    if unknown:
        raise ValueError(unknown)
    data = np.array(
        [[p.get(k, v) for k, v in defaults.items()] for t, p in keys], dtype=float
    )
    return dict(
        zip(defaults, PchipInterpolator(ts, data, axis=0)(time.clip(0, ts[-1])).T)
    )


def solve(keys, time, name=None, offset=None, hold=None):
    p = sample(keys, time)
    if name:
        polish.pose_filter(p, name)
    n = len(time)
    # Authoring uses positive left. Unreal uses positive right.
    face = Z(-p["yaw"]) @ X(p["roll"]) @ Y(p["fall"])
    spine = lambda d: face @ Z(-p["twist"] * d) @ X(p["side"] * d) @ Y(p["lean"] * d)
    shoulder = spine(1)
    desired = {
        0: face,
        1: face @ base,
        2: spine(0.20) @ base,
        11: spine(0.68) @ base,
        12: shoulder @ base,
        13: shoulder @ Z(-p["look"] * 0.5) @ Y(p["nod"] * 0.5) @ base,
        14: shoulder @ Z(-p["look"]) @ Y(p["nod"]) @ base,
    }
    for s, sign, leg, arm in [("l", -1, 3, 17), ("r", 1, 7, 37)]:

        def limb(a, ab, joint, tip):
            mat = face @ Y(-a) @ X(sign * ab)
            # Compensate for slight bends in the mesh's bind offsets.
            return mat @ swing(base @ rest[tip], np.array([[0.0, 0.0, -1.0]])) @ base

        desired[leg] = limb(p[s + "t"], p[s + "s"], leg, leg + 1)
        desired[leg + 1] = limb(
            p[s + "t"] - p[s + "k"], p[s + "s"] * 0.45, leg + 1, leg + 2
        )
        desired[leg + 2] = face @ Y(-p[s + "f"]) @ base
        desired[arm] = limb(p[s + "a"], p[s + "w"], arm, arm + 1)
        desired[arm + 1] = limb(p[s + "a"] + p[s + "e"], p[s + "h"], arm + 1, arm + 2)
    world = np.empty((n, 56, 3, 3))
    xyz = np.zeros((n, 56, 3))
    for j, k in enumerate(parents):
        world[:, j] = desired.get(j, world[:, k])
        if k >= 0:
            xyz[:, j] = xyz[:, k] + world[:, k] @ rest[j]
    xyz += np.column_stack((p["x"], -p["y"], p["z"]))[:, None, :] - xyz[:, 2:3, :]
    if offset is not None:
        xyz[:, :, :2] += offset[:, None, :]
    # Limit penetration using cleat tips, heels, pads and helmet envelope.
    support = {
        2: 0.115,
        3: 0.078,
        4: 0.062,
        5: 0.082,
        6: 0.046,
        7: 0.078,
        8: 0.062,
        9: 0.082,
        10: 0.046,
        12: 0.13,
        13: 0.08,
        14: 0.09,
        15: 0.135,
        17: 0.09,
        18: 0.055,
        20: 0.035,
        37: 0.09,
        38: 0.055,
        40: 0.035,
    }
    floor = np.min(np.stack([xyz[:, j, 2] - v for j, v in support.items()]), axis=0)
    xyz[:, :, 2] += np.maximum(-floor, 0.0)[:, None]
    targets = None
    if name and name != "MV05":
        polish.support(xyz, floor, name)
        targets = polish.cleats(xyz, p, name)
    # Lock low, supported cleats over short contacts using a two-bone solve.
    for j in (3, 7):
        hip = xyz[:, j]
        knee = xyz[:, j + 1].copy()
        shoe = xyz[:, j + 2].copy()
        if targets is not None:
            target = targets[:, 0 if j == 3 else 1]
            new, target = polish.bend_leg(
                knee,
                hip,
                shoe,
                target,
                np.linalg.norm(rest[j + 1]),
                np.linalg.norm(rest[j + 2]),
                face,
            )
            new, target = polish.smooth_chain(hip, knee, shoe, new, target, name)
        else:
            toefloor = xyz[:, j + 3, 2] - 0.046
            gap = np.minimum(shoe[:, 2] - 0.082, toefloor)
            on = (
                (gap < 0.048)
                & (hip[:, 2] > 0.53)
                & (np.abs(p["fall"]) < 38)
                & (np.abs(p["roll"]) < 38)
            )
            target = shoe.copy()
            for start, end in np.flatnonzero(
                np.diff(np.r_[False, on, False].astype(int))
            ).reshape(-1, 2):
                if end - start < 3:
                    continue
                block = shoe[start:end, :2]
                anchor = block[len(block) // 2]
                if np.max(np.linalg.norm(block - anchor, axis=-1)) > 0.20:
                    continue
                alpha = np.minimum(
                    1.0,
                    np.minimum(np.arange(len(block)) + 1, np.arange(len(block), 0, -1))
                    / 2,
                )
                target[start:end, :2] += (anchor - block) * alpha[:, None]
                target[start:end, 2] -= gap[start:end] * alpha
            d = target - hip
            length = np.linalg.norm(d, axis=1, keepdims=True).clip(1e-6)
            axis = d / length
            a, b = np.linalg.norm(rest[j + 1]), np.linalg.norm(rest[j + 2])
            length = np.clip(length, abs(a - b) + 1e-5, a + b - 1e-5)
            mid = (length**2 + a * a - b * b) / (2 * length)
            side = knee - hip
            side -= np.sum(side * axis, axis=1, keepdims=True) * axis
            bend = side / np.linalg.norm(side, axis=1, keepdims=True).clip(1e-8)
            new = hip + mid * axis + np.sqrt(np.maximum(a * a - mid * mid, 0)) * bend
            changed = (target != shoe).any(1)
            new[~changed] = knee[~changed]
        world[:, j] = swing(knee - hip, new - hip) @ world[:, j]
        world[:, j + 1] = swing(shoe - knee, target - new) @ world[:, j + 1]
        for k in (j + 1, j + 2, j + 3):
            xyz[:, k] = xyz[:, k - 1] + world[:, k - 1] @ rest[k]
    if targets is not None:
        # The filter can put a shoe just below the field at touchdown.
        residual = np.min(
            np.stack([xyz[:, j, 2] - v for j, v in support.items()]), axis=0
        )
        diff = np.maximum(-residual, 0)
        xyz[:, :, 2] += np.maximum(diff, polish.blur(diff, 1.1))[:, None]
    if hold is not None:
        polish.wrap_arms(name, *hold, time, xyz, world, swing)
    # Derive local rotations, with hemisphere continuity for Unreal.
    local = world.copy()
    local[:, 1:] = world[:, parents[1:]].transpose(0, 1, 3, 2) @ world[:, 1:]
    q = Rotation.from_matrix(local.reshape(-1, 3, 3)).as_quat().reshape(n, 56, 4)
    q[1:] *= np.cumprod(np.where((q[1:] * q[:-1]).sum(-1) < 0, -1, 1), axis=0)[
        :, :, None
    ]
    tr = np.broadcast_to(rest * 100, (n, 56, 3)).copy()
    tr[:, 0] = xyz[:, 0] * 100
    keys = np.concatenate([tr, q], axis=-1).astype("<f4")
    if not np.isfinite(keys).all():
        raise ValueError("invalid transforms")
    err = np.linalg.norm(
        np.diff(xyz[:, [2, 4, 5, 8, 9, 14, 20, 40]], axis=0), axis=-1
    ).max()
    xyz[:, :, 1] *= -1
    return keys, xyz, float(err)


def balltrack(spec, time, actors):
    if callable(spec):
        return np.asarray(spec(time, actors), dtype=float)
    if spec is None or spec is False:
        return None
    if isinstance(spec, str):
        return actors[0][:, 20 if spec == "left" else 40].copy()
    if isinstance(spec[0], str):
        if spec[0] == "switch":
            _, t0, t1 = spec
            a = np.clip((time[:, None] - t0) / (t1 - t0), 0, 1)
            return (1 - a) * actors[0][:, 40] + a * actors[0][:, 20]
        action, t, vx, vy, vz = spec
        arr = actors[0][:, 20 if action == "catchL" else 40].copy()
        if action == "catchBoth":
            arr = (actors[0][:, 20] + actors[0][:, 40]) * 0.5
        dt = time - t
        free = dt >= 0 if action == "release" else dt < 0
        arr[free] = arr[np.argmin(abs(dt))] + dt[free, None] * np.array([vx, vy, vz])
        arr[free, 2] -= 4.905 * dt[free] ** 2
        arr[:, 2] = arr[:, 2].clip(0.10)
        return arr
    t, v = zip(*spec)
    return PchipInterpolator(t, v)(time.clip(t[0], t[-1]))


def finger_keys(actors, ball):
    """Add a relaxed glove pose, close the grip near the ball, reopen on release."""
    for keys, xyz, _ in actors:
        n = len(keys)
        for hand, sign in [(20, 1), (40, -1)]:
            d = np.linalg.norm(
                np.diff(xyz[:, hand], axis=0, prepend=xyz[:1, hand]), axis=1
            )
            grip = np.zeros(n)
            if ball is not None:
                gap = np.linalg.norm(xyz[:, hand] - ball, axis=1)
                grip = np.interp(gap, [0.09, 0.18, 0.29], [1, 0.45, 0])
                grip = np.convolve(
                    np.pad(grip, 2, mode="edge"),
                    [0.05, 0.18, 0.54, 0.18, 0.05],
                    mode="valid",
                )
            move = np.clip(d * 6, 0, 1)
            # Local X flexes the digit toward the inside of the glove.
            phalanges = np.array(
                [
                    2.0,
                    3.0,
                    4.0,
                    7.0,
                    12.0,
                    7.0,
                    9.0,
                    14.0,
                    9.0,
                    11.0,
                    14.0,
                    10.0,
                    13.0,
                    16.0,
                    10.0,
                ]
            )
            curl = np.array(
                [
                    7.0,
                    13.0,
                    8.0,
                    17.0,
                    26.0,
                    15.0,
                    19.0,
                    29.0,
                    17.0,
                    21.0,
                    30.0,
                    19.0,
                    24.0,
                    32.0,
                    21.0,
                ]
            )
            angle = sign * (
                phalanges[None, :] * (1 + move[:, None] * 0.30)
                + curl[None, :] * grip[:, None]
            )
            q = keys[:, hand + 1 : hand + 16, 3:]
            q[:] = (
                Rotation.from_euler("x", angle.reshape(-1, 1), degrees=True)
                .as_quat()
                .reshape(n, 15, 4)
            )
            R = (
                Rotation.from_quat(keys[:, :, 3:].reshape(-1, 4))
                .as_matrix()
                .reshape(n, 56, 3, 3)
            )
            path = []
            k = hand
            while k >= 0:
                path.append(k)
                k = parents[k]
            mat = R[:, 0]
            for k in reversed(path[:-1]):
                mat = mat @ R[:, k]
            R[:, hand] = mat
            for j in range(hand + 1, hand + 16):
                p = parents[j]
                xyz[:, j] = xyz[:, p] + (R[:, p] @ rest[j]) * [1, -1, 1]
                R[:, j] = R[:, p] @ R[:, j]


def samples(clip, name=None):
    end = max(actor[-1][0] for actor in clip["actors"])
    assert 0 <= clip["event"] <= end + 1e-6 and end < 15
    time = np.arange(round(end * 60) + 1) / 60
    actors = [solve(k, time, name) for k in clip["actors"]]
    if name and len(actors) > 1:
        for i, offset in enumerate(polish.separate(actors)):
            hold = (
                (actors[0][1], clip["event"])
                if i == 1 and name in polish.holds
                else None
            )
            if hold is not None or np.max(abs(offset)) > 0.0001:
                actors[i] = solve(clip["actors"][i], time, name, offset, hold)
    ball = balltrack(clip.get("ball"), time, [a[1] for a in actors])
    if ball is not None:
        assert ball.shape == (len(time), 3) and np.isfinite(ball).all()
    finger_keys(actors, ball)
    return time, actors, ball


def prepare(name, clip):
    if name not in polish.refined:
        return clip
    clip = dict(
        clip,
        actors=[polish.refined[name]],
        note=clip["note"]
        + " Measured pose adjustments applied to the original key curves.",
    )
    if name == "SE03":
        clip["ball"] = ("catchL", clip["event"], -10, 1, -1)
    if name == "DR02":
        # The pass misses the extended fingers by a hand's breadth.
        clip["ball"] = [
            (0, (-2.83, -0.22, 2.04)),
            (0.16, (-1.01, -0.19, 1.97)),
            (0.32, (0.81, -0.16, 1.70)),
            (0.49, (2.75, -0.12, 1.13)),
            (0.68, (4.91, -0.08, 0.12)),
        ]
    if name == "RU03":
        clip["ball"] = lambda t, x: (x[0][:, 20] + x[0][:, 40]) * 0.5
    return clip


def emit(name, clip, group, tmp):
    meta = INDEX[name]
    clip = prepare(name, clip)
    time, actors, ball = samples(clip, name)
    if ball is not None:
        folder = ROOT / "Unreal/Rushyard/Content/Data/HandBall"
        folder.mkdir(exist_ok=True, parents=True)
        np.savetxt(
            folder / (name + ".csv"),
            ball * np.array([100, -100, 100]),
            delimiter=",",
            fmt="%.4f",
        )
    label = re.sub("[^A-Za-z0-9]+", "_", meta["name"]).strip("_")[:48]
    files = []
    for i, (keys, xyz, err) in enumerate(actors):
        item = f"HK_{name}_{label}_{i + 1}"
        files.append(item)
        if tmp:
            keys.tofile(tmp / (item + ".bin"))
    item = dict(
        actors=[np.round(a[1], 4).tolist() for a in actors],
        ball=None if ball is None else np.round(ball, 4).tolist(),
        keys=clip["actors"],
        files=files,
    )
    (OUT / f"{name}.js").write_text(
        "loadHand("
        + json.dumps(name)
        + ","
        + json.dumps(item, separators=(",", ":"), allow_nan=False)
        + ");"
    )
    return dict(
        id=name,
        name=meta["name"],
        group=group,
        category=meta["category"],
        cue=meta["cue"],
        exit=meta["exit"],
        priority=meta["priority"],
        ref=clip["ref"],
        note=clip["note"],
        event=clip["event"],
        frames=len(time),
        actors=len(actors),
        files=files,
        step=round(max(x[-1] for x in actors), 4),
    )


def main():
    arg = argparse.ArgumentParser()
    arg.add_argument("--bins", type=Path)
    arg.add_argument("--groups", nargs="*")
    args = arg.parse_args()
    OUT.mkdir(exist_ok=True)
    catalog = {}
    for path in sorted((HERE / "groups").glob("*.py")):
        if args.groups and path.stem not in args.groups:
            continue
        clips = runpy.run_path(str(path))["CLIPS"]
        for name, clip in clips.items():
            if name in catalog:
                raise ValueError("duplicate " + name)
            try:
                catalog[name] = emit(name, clip, path.stem, args.bins)
            except Exception:
                print(path, name, flush=True)
                raise
        print(path.stem, len(clips), flush=True)
    order = [catalog[k] for k in INDEX if k in catalog]
    if not args.groups:
        for r in order:
            path = HERE / "review" / (r["group"] + ".json")
            if path.exists():
                r["review"] = json.loads(path.read_text()).get(r["id"])
        (OUT / "catalog.js").write_text(
            "const hand="
            + json.dumps(
                dict(motions=order, bones=bones, parents=parents), separators=(",", ":")
            )
            + ";"
        )
        (OUT / "list.json").write_text(json.dumps(order, indent=1))
    print(len(order), "clips", sum(x["actors"] for x in order), "actors")


if __name__ == "__main__":
    main()
