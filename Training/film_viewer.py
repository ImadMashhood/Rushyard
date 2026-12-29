"""Publish only the measured football tracks to the dashboard."""

import json
from pathlib import Path

ROOT = Path(__file__).parent
OUT = ROOT / "references/skills"


def publish():
    data = (OUT / "football.json").read_text()
    assert len(json.loads(data)["joints"]) == 26
    template = (ROOT / "skeleton_view.html").read_text()
    temp = OUT / "Skeletons.tmp"
    temp.write_text(template.replace("/*TRACKS*/null", data))
    temp.replace(OUT / "Skeletons.html")


if __name__ == "__main__":
    publish()
