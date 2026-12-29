"""Build archived CMU examples for offline comparison only."""

import json
from pathlib import Path

import numpy as np
from scipy.ndimage import gaussian_filter1d

from cmu_stride import read_bvh
from pathway import PLAN

OUT = Path(__file__).parent / "references/skills"
# A subset of the hinge bodies are coincident. These are the distinct landmarks.
NAMES = (
    ["Hips", "LowerBack", "Spine", "Spine1", "Neck", "Neck1", "Head"]
    + [
        side + j
        for side in ("Right", "Left")
        for j in ("Shoulder", "Arm", "ForeArm", "Hand")
    ]
    + [
        side + j
        for side in ("Right", "Left")
        for j in ("UpLeg", "Leg", "Foot", "ToeBase")
    ]
)
LABELS = (
    ["Pelvis", "Lower spine", "Mid spine", "Chest", "Neck base", "Upper neck", "Head"]
    + [
        s + j
        for s in ("R · ", "L · ")
        for j in ("Clavicle", "Shoulder", "Elbow", "Wrist")
    ]
    + [s + j for s in ("R · ", "L · ") for j in ("Hip", "Knee", "Ankle", "Toe")]
    + ["R · Heel", "L · Heel"]
)
CHAINS = [
    [0, 1, 2, 3, 4, 5, 6],
    [3, 7, 8, 9, 10],
    [3, 11, 12, 13, 14],
    [0, 15, 16, 17, 18, 23, 17],
    [0, 19, 20, 21, 22, 24, 21],
]
# CMU frame windows, excluding the conversion T-pose. A secondary actor is
# included only for synchronized captures, never inferred across unrelated takes.
SOURCES = {
    "Cut": ("16_52", 0, 173, "Running turn · 90° left", "lower"),
    "Juke": ("78_20", 0, 230, "Feint left and drive right", "lower"),
    "Shuffle": ("78_29", 0, 171, "Defensive side steps", "lower"),
    "Backpedal": ("111_01", 260, 620, "Backward walking · foot sequence only", "lower"),
    "Pivot": ("78_31", 185, 480, "Pivot and reset", "lower"),
    "Spin": ("102_11", 0, 174, "Offensive spin left", "lower"),
    "Carry": ("143_22", 105, 218, "Football catch and tuck · arm position", "arms"),
    "Protect": ("33_01", 682, 811, "Football reception · gather toward chest", "arms"),
    "Switch hands": (
        "79_91",
        46,
        204,
        "Football handling · two-hand transition proxy",
        "arms",
    ),
    "Handoff": ("34_01", 525, 665, "Football reception · hand alignment proxy", "arms"),
    "Absorb": (
        "19_03+18_03",
        65,
        330,
        "Resisting a pull · balance under load",
        "balance",
    ),
    "Push": ("81_05", 321, 670, "Pushing a weighted object · stance proxy", "brace"),
    "Resist": ("19_05+18_05", 50, 338, "Resisting an elbow pull", "balance"),
    "Grip": ("18_05+19_05", 0, 184, "Contact at the elbow · arm reach", "brace"),
    "Pull": ("18_03+19_03", 74, 342, "Pull against a resisting partner", "brace"),
    "Escape": (
        "19_05+18_05",
        175,
        430,
        "Moving against a hold · recovery proxy",
        "balance",
    ),
    "Run through contact": (
        "127_13",
        0,
        185,
        "Running side step · leg recovery only",
        "lower",
    ),
    "Contest": (
        "19_03+18_03",
        155,
        503,
        "Paired resistance · contest for leverage",
        "balance",
    ),
}


def extract(clip, begin, end):
    p, _fps = read_bvh(OUT / "raw" / (clip + ".bvh"))
    if end > len(p["Hips"]):
        raise ValueError(clip)
    # Right-handed axes, Z up. Centimetres rounded only for the browser.
    points = (
        np.stack([p[k] for k in NAMES], axis=1)[:, :, [0, 2, 1]]
        * np.array([1, -1, 1])
        * (0.0254 / 0.45)
    )
    points = gaussian_filter1d(points, 1.4, axis=0)[begin:end:4]
    # BVH shoulders share the thorax pivot, and LowerBack shares the pelvis.
    # Separate coincident landmarks using measured torso and clavicle directions.
    original = points.copy()
    trunk = original[:, 3] - original[:, 0]
    points[:, 1] = original[:, 0] + 0.2 * trunk
    points[:, 2] = original[:, 0] + 0.49 * trunk
    points[:, 3] = original[:, 0] + 0.80 * trunk
    points[:, 4] = original[:, 3] + 0.40 * trunk
    points[:, 5:7] += 0.40 * trunk[:, None]
    for i in (7, 11):
        points[:, i : i + 4] += 0.35 * trunk[:, None]
        points[:, i] += 0.14 * (original[:, i + 1] - original[:, i])
    return points


def heels(points):
    # Approximate the rear edge of the foot from the ankle and toe axis.
    ankle = points[..., [17, 21], :]
    axis = points[..., [18, 22], :] - ankle
    heel = ankle - 0.32 * axis
    heel[..., 2] = ankle[..., 2] - 0.053
    return np.concatenate((points, heel), axis=-2)


def build():
    catalog = []
    arrays = {}
    for gen, name, _ in PLAN:
        if gen not in (6, 7, 8):
            continue
        clips, start, stop, desc, focus = SOURCES[name]
        frames = heels(
            np.stack([extract(c, start, stop) for c in clips.split("+")], axis=1)
        )
        frames[:, :, :, 2] -= np.percentile(frames[:, :, [18, 22, 23, 24], 2], 2)
        frames[:, :, :, :2] -= frames[:, :, 0:1, :2].mean((0, 1), keepdims=True)
        assert np.isfinite(frames).all()
        arrays[name] = frames.astype("f")
        catalog.append(
            {
                "gen": gen,
                "name": name,
                "clips": clips,
                "desc": desc,
                "focus": focus,
                "first": start + 1,
                "frames": np.rint(frames * 1000).astype(int).tolist(),
            }
        )
    assert len(arrays) == len(SOURCES)
    np.savez_compressed(OUT / "skeletons.npz", **arrays)
    index = [
        {**{k: v for k, v in c.items() if k != "frames"}, "count": len(c["frames"])}
        for c in catalog
    ]
    (OUT / "index.json").write_text(json.dumps(index, indent=2))
    payload = json.dumps(
        {"names": LABELS, "chains": CHAINS, "catalog": catalog}, separators=(",", ":")
    )
    (OUT / "Legacy.html").write_text(
        (Path(__file__).parent / "legacy_skeleton_view.html")
        .read_text()
        .replace("/*TRACKS*/null", payload)
    )
    print(
        len(catalog),
        "drills",
        sum(len(c["frames"]) for c in catalog),
        "frames",
        len(LABELS),
        "landmarks",
    )


if __name__ == "__main__":
    build()
