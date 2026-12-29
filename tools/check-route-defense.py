"""Verify -YardDefenseCheck logs from Play Safety Practice at a fixed 30 fps."""
from pathlib import Path
import sys


def check(path):
    log = Path(path).read_text(errors="replace")
    frames = {}
    for line in log.splitlines():
        if "CoverageTest frame=" in line:
            data = dict(field.split("=") for field in line.split("CoverageTest ")[1].split())
            frames[int(data["frame"])] = data
    assert frames and 330 in frames, f"{path} did not finish the second throw"
    for step, slot, lb, rb in [
        (10, 9, 0, 0), (180, 9, 1, 0), (188, 8, 1, 0), (198, 9, 1, 0),
        (214, 0, 1, 1), (220, 9, 1, 0),
    ]:
        row = frames[step]
        assert [int(row[k]) for k in ("user", "LB", "RB", "visible")] == [
            slot, lb, rb, rb
        ], (step, row)
    assert float(frames[10]["depth"]) == 9.5
    assert float(frames[180]["depth"]) == 4.3
    assert frames[10]["pair"] != frames[180]["pair"]
    assert float(frames[60]["x"]) > float(frames[10]["x"]) + 1
    for start in (33, 227):
        assert any(start < i < start+100 and r["ball"] == "1" for i, r in frames.items())
    assert all(r["RB"] == r["visible"] == "0" for i, r in frames.items() if i < 204 or i >= 220)
    assert "Fatal error" not in log and "Assertion failed:" not in log
    print(f"{path} passed safety movement, two throws, linebacker depth, Tab and QB/RB restoration")


if __name__ == "__main__":
    for arg in sys.argv[1:]:
        check(arg)
