"""Schedule shared by the contact trainer, queue and read-only dashboard."""

import json
from pathlib import Path

RUNS = Path(__file__).resolve().parent / "runs"
QUEUE = RUNS / "contact-queue.json"
STAGES = {
    "5-6": ("5.6", "Sideways chest hits", 5.0),
    "5-7a": ("5.7A", "Chest hits from all angles", 4.0),
    "5-7b": ("5.7B", "Chest hits from all angles", 5.0),
    "5-8": ("5.8", "Shoulders, hips and legs", 5.0),
}


def folder(key):
    if key not in STAGES:
        raise ValueError(key)
    return RUNS / f"gen{key}"


def read(key):
    p = folder(key) / "progress.json"
    return json.loads(p.read_text()) if p.exists() else None


def earlier(key):
    return list(STAGES)[: list(STAGES).index(key)]


def overview():
    info = (
        json.loads(QUEUE.read_text()) if QUEUE.exists() else {"status": "Unscheduled"}
    )
    rows = []
    current = "5-6"
    for k, (label, title, speed) in STAGES.items():
        s = read(k)
        row = dict(
            key=k, label=label, title=title, speed=speed, limit=100, ready=bool(s)
        )
        if s:
            current = k
            best = s["history"][s["best"]]
            row.update(
                status=s["status"],
                round=s["round"],
                limit=s["limit"],
                best=s["best"],
                score=best["score"],
                passed=best["passed"],
            )
        elif info.get("stage") == k:
            row["status"] = info["status"]
        else:
            row["status"] = (
                "Queued"
                if info["status"] in ("Waiting", "Starting", "Running")
                else "Pending"
            )
        rows.append(row)
    return dict(current=current, stages=rows, queue=info)
