"""Extract unit bone directions in runner coordinates from the cgspeed CMU BVHs."""

from pathlib import Path

import numpy as np
from scipy.ndimage import gaussian_filter1d
from scipy.spatial.transform import Rotation

ROOT = Path(__file__).resolve().parent / "references" / "cmu"
CLIPS = ("127_08", "143_01")
LIMBS = (
    ("UpLeg", "Leg"),
    ("Leg", "Foot"),
    ("Foot", "ToeBase"),
    ("Arm", "ForeArm"),
    ("ForeArm", "Hand"),
)


def read_bvh(path):
    tree, motion = path.read_text().split("MOTION")
    lines = motion.strip().splitlines()
    fps = 1 / float(lines[1].split()[-1])
    # First frame is the conversion T pose, not a sample.
    frames = np.loadtxt(lines[3:])
    assert frames.shape[0] == int(lines[0].split()[-1]) - 1 and abs(fps - 120) < 0.01
    names = []
    parents = []
    offsets = []
    stack = []
    for line in tree.splitlines():
        words = line.split()
        if not words:
            continue
        if words[0] in ("ROOT", "JOINT"):
            nxt = len(names)
            names.append(words[1])
            parents.append(stack[-1] if stack else -1)
        elif words[0] == "End":
            nxt = None
        elif words[0] == "{":
            stack.append(nxt)
        elif words[0] == "}":
            stack.pop()
        elif words[0] == "OFFSET" and stack[-1] is not None:
            offsets.append(np.array(words[1:], float))
        elif words[0] == "CHANNELS":
            assert words[-3:] == ["Zrotation", "Yrotation", "Xrotation"]
    local = (
        Rotation.from_euler("ZYX", frames[:, 3:].reshape(-1, 3), degrees=True)
        .as_matrix()
        .reshape(len(frames), len(names), 3, 3)
    )
    pos = {"Hips": frames[:, :3]}
    for i, name in enumerate(names[1:], 1):
        j = parents[i]
        pos[name] = pos[names[j]] + local[:, j] @ offsets[i]
        local[:, i] = local[:, j] @ local[:, i]
    return pos, fps


def capture(path):
    pos, fps = read_bvh(path)
    frames = pos["Hips"]
    forward = pos["Hips"][-1] - pos["Hips"][0]
    forward[1] = 0
    speed = np.linalg.norm(forward) * fps / (len(frames) - 1) * 0.0254 / 0.45
    forward /= np.linalg.norm(forward)
    basis = np.stack([forward, np.cross([0, 1, 0], forward), [0, 1, 0]], axis=1)
    relative = {k: (v - pos["Hips"]) @ basis for k, v in pos.items()}
    segments = np.stack(
        [
            relative[side + b] - relative[side + a]
            for side in ("Right", "Left")
            for a, b in LIMBS
        ],
        axis=1,
    )
    segments = gaussian_filter1d(segments, 1.5, axis=0)
    segments /= np.linalg.norm(segments, axis=-1, keepdims=True)

    # Find the most repeatable full cycle, with both ends inside captured data.
    def match(period):
        diff = segments[period:] - segments[:-period]
        return np.mean(diff**2)

    period = min(range(49, min(90, len(frames) - 10)), key=match)
    phase = np.argmin(relative["RightFoot"][:, 0])
    bins = np.arange(64) / 64
    distance = (np.arange(len(frames))[:, None] - phase) / period - bins
    weights = np.exp(-0.5 * ((distance - np.round(distance)) / 0.025) ** 2)
    cycle = np.einsum("tb,tjc->bjc", weights, segments) / weights.sum(0)[:, None, None]
    cycle /= np.linalg.norm(cycle, axis=-1, keepdims=True)
    return cycle, speed, period / fps, np.sqrt(match(period))


if __name__ == "__main__":
    data = []
    for clip in CLIPS:
        cycle, speed, period, error = capture(ROOT / (clip + ".bvh"))
        print(clip, speed, period, error, cycle[0, 0:2])
        assert 0.40 < period < 0.78 and error < 0.32
        data.append((cycle, speed, period))
    cycles, speeds, periods = map(np.array, zip(*data))
    np.savez(ROOT / "strides.npz", cycles=cycles, speeds=speeds, periods=periods)
