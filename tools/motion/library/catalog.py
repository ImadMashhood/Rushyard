"""Read only existing captures. Keep Unreal tracks, position samples and film distinct."""

import ast
import csv
import json
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
LIB = ROOT / "AnimationLibrary"
UE = ROOT / "Unreal/Rushyard/Content/AnimationLibrary"
scratch = Path(sys.argv[1])
assert (scratch / "verify2.log").read_text().count("AnimLibrary verified RY_") == 28
UE.mkdir(exist_ok=True)
for asset in (scratch / "Content/AnimationLibrary").glob("*.uasset"):
    dest = UE / asset.name
    if dest.exists() and dest.read_bytes() != asset.read_bytes():
        raise ValueError(f"Existing asset differs: {dest}")
    if not dest.exists():
        shutil.copyfile(asset, dest)
assert len(list(UE.glob("RY_*.uasset"))) == 28


def put(path, obj):
    path.write_text(
        "window.accept("
        + json.dumps(obj, separators=(",", ":"), allow_nan=False)
        + ");\n"
    )


def readtable(path):
    with path.open() as f:
        return list(csv.DictReader(f))


def meta(file, key):
    return json.JSONDecoder().raw_decode((ROOT / file).read_text().split(key, 1)[1])[0]


def film_info(id, src):
    dst = LIB / f"film/{id}.mp4"
    if not dst.exists():
        subprocess.run(
            [
                "ffmpeg",
                "-loglevel",
                "error",
                "-i",
                ROOT / "docs/screenshots" / src,
                "-map",
                "0:v:0",
                "-c",
                "copy",
                "-movflags",
                "+faststart",
                dst,
            ],
            check=True,
        )
    thumb = LIB / f"thumb/{id}.jpg"
    if not thumb.exists():
        subprocess.run(
            [
                "ffmpeg",
                "-v",
                "error",
                "-ss",
                "1.65",
                "-i",
                dst,
                "-frames:v",
                "1",
                "-vf",
                "scale=224:-2",
                "-q:v",
                "3",
                thumb,
            ],
            check=True,
        )


catalog = []
first = ["Sprint", "Cutback", "Pass release", "Reception", "Wall vault", "Pursuit"]
cues = [
    [[0, "Start"], [35, "Full stride"]],
    [[0, "Handoff"], [60, "Cut"], [87, "Exit"]],
    [[10, "Snap"], [46, "Release"]],
    [[46, "Throw"], [75, "Catch"]],
    [[0, "Handoff"], [47, "Vault"]],
    [[32, "First grip"], [49, "Whistle"]],
]
extra = meta("docs/field-tests.html", "const data=")
categories = [
    "Running",
    "Running",
    "Passing",
    "Receiving",
    "Carrying",
    "Contact",
    "Running",
    "Passing",
    "Carrying",
    "Carrying",
    "Carrying",
    "Contact",
    "Contact",
    "Contact",
    "Post-play",
    "Passing",
    "Post-play",
    "Post-play",
]
for num in range(1, 19):
    id = f"{num:02d}"
    title = first[num - 1] if num <= 6 else extra[num - 7]["name"]
    events = cues[num - 1] if num <= 6 else extra[num - 7]["events"]
    assets = sorted(UE.glob(f"RY_{id}_*.uasset"))
    actors = []
    for asset in assets:
        path = scratch / "Saved" / (asset.stem + ".csv")
        rows = readtable(path)
        assert len(rows) == 144 * 56
        bones = [r["bone"] for r in rows[:56]]
        parents = [int(r["parent"]) for r in rows[:56]]
        xyz = [
            [
                [round(float(r["world" + c]) / 100, 5) for c in "XYZ"]
                for r in rows[f : f + 56]
            ]
            for f in range(0, len(rows), 56)
        ]
        actors.append(dict(name=asset.stem, xyz=xyz))
    ball_path = next((scratch / "Saved").glob(f"RY_{id}_*_Ball.csv"))
    ball = [
        None if r["visible"] == "0" else [float(r[c + "_cm"]) / 100 for c in "xyz"]
        for r in readtable(ball_path)
    ]
    assert len(ball) == 144
    put(
        LIB / f"tracks/{id}.js",
        dict(id=id, bones=bones, parents=parents, actors=actors, ball=ball, hip=2),
    )
    with zipfile.ZipFile(LIB / f"curves/{id}.zip", "w", zipfile.ZIP_DEFLATED) as z:
        for asset in assets:
            raw = scratch / "Saved" / (asset.stem + ".csv")
            z.write(raw, raw.name)
        z.write(ball_path, ball_path.name)
    catalog.append(
        dict(
            id=id,
            name=title,
            category=categories[num - 1],
            group="Drills",
            events=events,
            frames=144,
            fps=60,
            film=True,
            tracks=id,
            assets=[a.stem for a in assets],
            source="Rushyard · Motion Lab",
        )
    )

rig = json.loads((ROOT / "art/Field/rig.json").read_text())
names = list(rig)
parents = [names.index(r[1]) if r[1] else -1 for r in rig.values()]


def track(id, frames, target=None, planar=False):
    assert all(len(p) == 23 for p in frames)
    put(
        LIB / f"tracks/{id}.js",
        dict(
            id=id,
            bones=names,
            parents=parents,
            actors=[dict(name=id, xyz=frames)],
            hip=0,
            target=target,
            planar=planar,
        ),
    )


run = ROOT / "Training/runs/gen5-5"
state = json.loads((run / "progress.json").read_text())
for i, key in enumerate([r["key"] for r in state["passed"]] + [state["bestKey"]]):
    options = []
    for row in reversed(state["history"]):
        if row["phase"] != i:
            continue
        k = row["key"]
        d = json.loads((run / "attempts" / f"{k}.json").read_text())
        assert len(d["xyz"]) == 301 and len(d["target"]) == 300
        track(k, d["xyz"], d["target"])
        options.append(
            dict(
                key=k,
                round=row["round"],
                lane=d["lane"],
                saved=row["kept"],
                score=round(row["checks"][0]["score"], 1),
            )
        )
    events = [
        [[0, "Start"]],
        [[0, "Start"], [90, "Change pace"], [210, "Ease off"]],
        [[0, "Start"], [105, "Brake"], [195, "Restart"]],
    ][i]
    catalog.append(
        dict(
            id="runner" + str(i),
            name=state["phases"][i],
            category="Gen 5.5",
            group="Training",
            tracks=key,
            events=events,
            options=options,
            fps=30,
            frames=301,
            source="Gen 5.5 · Recorded test lane",
        )
    )
for index in range(5):
    path = "Training/runs/gen5-02/"
    d = (
        meta(path + f"stage-{index}.html", "const d=")
        if index < 4
        else json.loads((ROOT / path / "attempts/331.json").read_text())
    )
    id = f"pace{index}"
    track(id, [[[x, 0, z] for x, z in pose] for pose in d["after"]], planar=True)
    rnd = d.get("bestRound", d.get("frameRound"))
    catalog.append(
        dict(
            id=id,
            name=f"Run · {d['practiceSpeed']:.2f} m/s",
            category="Gen 5",
            group="Training",
            tracks=id,
            events=[],
            fps=30,
            frames=len(d["after"]),
            source=f"Gen 5 · Round {rnd} · Side view",
        )
    )
for gen in range(1, 5):
    id = f"gen{gen}"
    film_info(id, f"AthleteReview/Gen-{gen}.mp4")
    catalog.append(
        dict(
            id=id,
            name=f"Generation {gen}",
            category="Gen 1–4",
            group="Training",
            events=[],
            film=True,
            frames=456,
            fps=30,
            source="Athlete review · Recording",
        )
    )

for id, name, file, n, fps, events in [
    ("sweep", "Handoff and pursuit", "Field/Breakaway.mp4", 721, 30, []),
    (
        "contact",
        "Four contact trials",
        "Pro/ContactLab.mp4",
        480,
        30,
        [[0, "Head-on"], [120, "Angle 1"], [240, "Angle 2"], [360, "Spin"]],
    ),
    (
        "fourth",
        "Fourth down",
        "Pro/FourthDown-Pace.mp4",
        587,
        29.97,
        ast.literal_eval(
            (ROOT / "docs/pace-review.html")
            .read_text()
            .split("const events=", 1)[1]
            .split(";", 1)[0]
        ),
    ),
]:
    film_info(id, file)
    catalog.append(
        dict(
            id=id,
            name=name,
            category="Film",
            group="Plays",
            film=True,
            events=events,
            fps=fps,
            frames=n,
            source="Game recording" + (" · Half speed" if id == "contact" else ""),
        )
    )
(LIB / "catalog.js").write_text(
    "const catalog=" + json.dumps(catalog, ensure_ascii=False, indent=1) + ";\n"
)
print("Entries", len(catalog), "tracks", len(list((LIB / "tracks").glob("*.js"))))
