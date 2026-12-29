"""Retain a reduced previous-pose overlay and compare the same frames and tests."""

import argparse
import csv
import gzip
import json
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
BACKUP = HERE / "first-pass.json.gz"
OUT = HERE.parents[2] / "AnimationLibrary/hand"
JOINTS = list(range(2, 21)) + list(range(36, 41))


def read(path):
    return json.loads(path.read_text().split(",", 1)[1][:-2])


def quality(actors):
    drift, frames, peaks, overlap, pairs, ground = 0, 0, [], 0, 0, 0
    for i, x in enumerate(actors):
        floor = np.minimum(x[:, [5, 9], 2] - 0.082, x[:, [6, 10], 2] - 0.046)
        down = (floor < 0.035) & (x[:, 2:3, 2] > 0.55)
        stance = down[1:] & down[:-1]
        frames += int(stance.sum())
        drift += float(
            np.linalg.norm(np.diff(x[:, [5, 9], :2], axis=0), axis=-1)[stance].sum()
        )
        ground += int((floor.min(1) < -0.001).sum())
        peaks.append(
            float(
                np.linalg.norm(
                    np.diff(x[:, [2, 4, 5, 8, 9, 15, 20, 40]], n=2, axis=0), axis=-1
                ).max()
            )
        )
        for y in actors[:i]:
            overlap += int((np.linalg.norm(y[:, 15] - x[:, 15], axis=1) < 0.27).sum())
            pairs += len(x)
    return {
        "drift": round(drift, 5),
        "samples": frames,
        "peak": round(sum(peaks), 5),
        "overlap": overlap,
        "pairs": pairs,
        "below": ground,
    }


def save(folder):
    with gzip.open(BACKUP, "xt", compresslevel=5) as f:
        for item in json.loads((folder / "list.json").read_text()):
            a = np.array(read(folder / (item["id"] + ".js"))["actors"])
            print(
                json.dumps(
                    {
                        "id": item["id"],
                        "ref": item["ref"],
                        "event": item["event"],
                        "frames": item["frames"],
                        "stats": quality(a),
                        "fit": item["comparison"],
                        "actors": np.rint(a[:, :, JOINTS] * 1000).astype(int).tolist(),
                    },
                    separators=(",", ":"),
                ),
                file=f,
            )


def compare(folder, write):
    index = {m["id"]: m for m in json.loads((folder / "list.json").read_text())}
    results = []
    with gzip.open(BACKUP, "rt") as f:
        for line in f:
            old = json.loads(line)
            k = old["id"]
            m = index[k]
            assert all(m[j] == old[j] for j in ("ref", "frames", "event"))
            path = folder / (k + ".js")
            data = read(path)
            a = np.array(data["actors"])
            new = quality(a)
            changed = not np.array_equal(
                old["actors"], np.rint(a[:, :, JOINTS] * 1000).astype(int)
            )
            if write:
                data["previous"] = {
                    "joints": JOINTS,
                    "actors": old["actors"],
                    "fit": old["fit"].get("passed"),
                    "changed": changed,
                }
                path.write_text(
                    "loadHand("
                    + json.dumps(k)
                    + ","
                    + json.dumps(data, separators=(",", ":"))
                    + ");"
                )
            row = {"id": k, "changed": changed}
            for suffix, stats, fit in [
                ("before", old["stats"], old["fit"]),
                ("after", new, m.get("comparison", {})),
            ]:
                for field, value in stats.items():
                    row[field + "_" + suffix] = value
                row["matches_" + suffix] = fit.get("passed", 0)
            results.append(row)
    assert len(results) == len(index)
    if write:
        with (folder / "pass-review.csv").open("w") as f:
            w = csv.DictWriter(f, fieldnames=list(results[0]))
            w.writeheader()
            w.writerows(results)
    print(
        len(results),
        "motions",
        sum(r["changed"] for r in results),
        "changed at mm precision",
    )
    print({j: round(sum(r[j] for r in results), 4) for j in list(results[0])[2:]})
    for j in ["drift", "peak", "overlap"]:
        diff = sorted(
            [
                (round(row[j + "_after"] - row[j + "_before"], 4), row["id"])
                for row in results
            ]
        )
        print(
            j,
            "improved",
            sum(d < 0 for d, k in diff),
            "worse",
            sum(d > 0 for d, k in diff),
            "worst",
            diff[-6:],
        )


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--save", type=Path)
    ap.add_argument("--folder", type=Path, default=OUT)
    ap.add_argument("--write", action="store_true")
    args = ap.parse_args()
    if args.save:
        save(args.save)
    compare(args.folder, args.write)
