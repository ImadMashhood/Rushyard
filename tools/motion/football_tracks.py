"""Extract football-only 2D tracks. Input is silent local video, output is measurements."""

import argparse
import csv
import io
import json
from pathlib import Path
from zipfile import ZipFile

import cv2
import numpy as np
import track
from track_feet import LANDMARKS

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "Training/references/skills"
# Coordinates are in the labelled thumbnail plane. Interpolate athlete crop
# bounds, never missing poses. Ball keyframes are hand-labelled, not inferred.
CLIPS = [
    {
        "gen": 7,
        "name": "Sideline carry",
        "width": 300,
        "roles": ["Runner"],
        "note": "Right arm tuck approaching the pylon. Only marked ball heights inform Carry and Protect.",
        "boxes": [
            {
                2212: [116, 6, 211, 130],
                2227: [116, 0, 198, 134],
                2242: [122, 0, 202, 145],
                2257: [111, 5, 201, 160],
                2272: [110, 11, 196, 168],
                2287: [108, 29, 179, 155],
                2294: [110, 32, 180, 157],
            }
        ],
        "ball": {
            2212: [154, 38],
            2219: [150, 30],
            2227: [155, 30],
            2234: [161, 45],
            2242: [165, 46],
            2249: [150, 51],
            2257: [143, 63],
            2264: [137, 60],
            2272: [139, 70],
            2279: [144, 75],
            2287: [142, 70],
            2294: [141, 69],
        },
    },
    {
        "gen": 6,
        "name": "Cut behind a block",
        "width": 260,
        "roles": ["Runner"],
        "note": "Direction change with both hands on the ball. Ends before the blocker hides the runner.",
        "boxes": [
            {
                3942: [79, 12, 138, 146],
                3948: [52, 32, 125, 145],
                3954: [54, 31, 145, 140],
                3960: [74, 30, 148, 130],
            }
        ],
        "ball": {3948: [109, 76], 3950: [108, 79], 3954: [118, 78], 3958: [117, 75]},
    },
    {
        "gen": 7,
        "name": "Handoff · mesh and exit",
        "width": 210,
        "roles": ["Runner", "Quarterback"],
        "note": "The quarterback meets the runner behind the line. Bodies hide the exchange. Only visible upper bodies are shown.",
        "boxes": [
            {
                5295: [77, 8, 132, 80],
                5301: [76, 9, 125, 81],
                5308: [61, 9, 119, 97],
                5314: [51, 12, 111, 104],
            },
            {
                5295: [148, 21, 209, 87],
                5301: [122, 17, 175, 87],
                5308: [103, 6, 145, 66],
                5314: [89, 3, 123, 57],
            },
        ],
        "event": [5299, 5306],
        "upper": True,
        "ball": {5306: [98, 52], 5308: [95, 54], 5310: [89, 52], 5312: [77, 49]},
    },
    {
        "gen": 8,
        "name": "Pressure from behind",
        "width": 300,
        "roles": ["Passer", "Defender"],
        "note": "A defender closes on the passer and wraps the torso. Overlap obscures the far arm. Cut before the pile.",
        "boxes": [
            {
                2384: [81, 29, 159, 150],
                2395: [79, 30, 148, 149],
                2404: [80, 35, 145, 147],
                2411: [94, 36, 155, 150],
            },
            {
                2384: [14, 44, 94, 148],
                2395: [25, 43, 113, 145],
                2404: [52, 44, 120, 145],
                2411: [70, 37, 125, 148],
            },
        ],
        "event": [2390, 2398],
        "ball": {2387: [132, 76], 2390: [132, 77], 2392: [132, 76]},
    },
    {
        "gen": 8,
        "name": "Running shoulder contact",
        "width": 300,
        "roles": ["White jersey", "Black jersey"],
        "note": "Off-ball contact and forward drive during an interception. No possession is attributed to either player.",
        "boxes": [
            {
                4984: [66, 91, 139, 168],
                4993: [97, 70, 163, 162],
                5002: [125, 43, 191, 142],
                5014: [145, 34, 212, 136],
                5023: [151, 33, 230, 138],
            },
            {
                4984: [21, 88, 104, 168],
                4993: [46, 70, 146, 155],
                5002: [91, 49, 157, 141],
                5014: [99, 36, 187, 134],
                5023: [116, 35, 201, 138],
            },
        ],
    },
    {
        "gen": 9,
        "name": "Low attempt · runner escapes",
        "width": 260,
        "roles": ["Runner", "Defender"],
        "note": "The runner steps past a low reach. The defender goes down. The view cannot establish a secure grip.",
        "boxes": [
            {
                2119: [131, 14, 177, 104],
                2131: [111, 11, 168, 103],
                2140: [100, 10, 157, 109],
                2152: [80, 5, 137, 114],
            },
            {
                2119: [176, 24, 227, 106],
                2131: [157, 33, 208, 111],
                2140: [120, 71, 217, 112],
                2152: [100, 86, 210, 115],
            },
        ],
        "event": [2132, 2139],
    },
    {
        "gen": 9,
        "name": "Two defenders · takedown",
        "width": 280,
        "roles": ["Passer", "Near defender"],
        "note": "Two defenders close. Helmet marks follow the passer and the near defender through heavy overlap. The far defender is untracked.",
        "boxes": [
            {
                3018: [85, 46, 120, 122],
                3030: [88, 43, 124, 123],
                3045: [65, 42, 109, 123],
                3054: [48, 53, 97, 124],
                3063: [34, 76, 89, 122],
                3069: [24, 94, 74, 125],
            },
            {
                3018: [112, 50, 145, 120],
                3030: [107, 54, 139, 122],
                3045: [80, 62, 127, 123],
                3054: [66, 80, 126, 126],
                3063: [55, 94, 120, 125],
                3069: [42, 97, 120, 125],
            },
        ],
        "event": [3026, 3032],
        "helmets": {
            3018: [[107, 51], [129, 60]],
            3024: [[115, 50], [126, 66]],
            3030: [[111, 50], [119, 71]],
            3036: [[101, 49], [110, 74]],
            3042: [[96, 50], [101, 73]],
            3048: [[89, 54], [93, 80]],
            3054: [[82, 66], [85, 91]],
            3060: [[70, 77], [78, 100]],
            3063: [[61, 87], [67, 103]],
            3069: [[45, 104], [54, 112]],
        },
    },
    {
        "gen": 9,
        "name": "Dive · incomplete pass",
        "width": 300,
        "roles": ["Receiver", "Defender"],
        "note": "The defender dives through the catch point. The ball comes loose. This is not a completed tackle.",
        "boxes": [
            {4788: [49, 20, 112, 133], 4794: [24, 9, 90, 136], 4800: [25, 4, 100, 139]},
            {
                4788: [75, 34, 149, 134],
                4794: [74, 39, 191, 136],
                4800: [91, 79, 238, 148],
            },
        ],
        "ball": {4788: [98, 48], 4795: [45, 82], 4798: [24, 123], 4800: [17, 133]},
    },
]


def sample(video, model, clip):
    actor_boxes = clip["boxes"]
    start = min(actor_boxes[0])
    end = max(actor_boxes[0])
    video.set(cv2.CAP_PROP_POS_FRAMES, start)
    frames = []
    for t in range(start, end + 1):
        ok, img = video.read()
        if not ok or round(video.get(1)) != t + 1:
            raise RuntimeError(f"Missing frame {t}")
        scale = img.shape[1] / clip["width"]
        poses = []
        for boxes in actor_boxes:
            box = np.array(
                [np.interp(t, list(boxes), col) for col in zip(*boxes.values())]
            )
            joints = track.pose(model, img, box * scale)
            joints[:, :2] /= scale
            if clip.get("upper"):
                joints[[11, 12, 13, 14, 15, 16, 19, 20, 21, 22, 23, 24, 25], 2] = 0
            poses.append(joints.round(3).tolist())
        frames.append({"t": t, "poses": poses, "ball": clip.get("ball", {}).get(t)})
    return dict(
        {k: v for k, v in clip.items() if k not in ("boxes", "ball")},
        source=clip.get("source", "629070"),
        fps=video.get(5),
        frames=frames,
    )


def shuttles():
    folder = ROOT / "art/MotionLab"
    with ZipFile(folder / "ShuttleTracks.zip") as z:
        for row in csv.DictReader(
            (folder / "ShuttleCuts.csv").read_text().splitlines()
        ):
            key = row["window"]
            start, end = (int(row[k]) for k in ("plant_frame", "release_frame"))
            frames = {}
            raw = z.read(f"soles/{key}/joints.csv")
            for p in csv.DictReader(io.StringIO(raw.decode())):
                t = int(p["frame"])
                if start - 10 <= t <= end + 10:
                    frames.setdefault(t, {})[p["joint"]] = [
                        round(float(p[k]), 3) for k in ("x", "y", "confidence")
                    ]
            yield {
                "gen": 6,
                "name": "Shuttle · " + key,
                "roles": ["Runner"],
                "source": "combine",
                "fps": 30000 / 1001,
                "note": row["note"],
                "event": [start, end],
                "frames": [
                    {"t": t, "poses": [[joints[j] for j in LANDMARKS]]}
                    for t, joints in sorted(frames.items())
                ],
            }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("film", type=Path)
    args = parser.parse_args()
    cv2.setNumThreads(1)
    model = track.session("feet", Path.home() / ".cache/rushyard-motion", 1)
    clips = []
    for clip in CLIPS:
        path = args.film / (clip.get("source", "629070") + ".mp4")
        cap = cv2.VideoCapture(str(path), cv2.CAP_FFMPEG, [cv2.CAP_PROP_N_THREADS, 2])
        clips.append(sample(cap, model, clip))
        cap.release()
    clips.extend(shuttles())
    data = {"joints": LANDMARKS, "clips": clips}
    path = OUT / "football.json"
    path.write_text(json.dumps(data, separators=(",", ":"), allow_nan=False))
    print(path, len(clips), sum(len(c["frames"]) for c in clips), "frames")


if __name__ == "__main__":
    main()
