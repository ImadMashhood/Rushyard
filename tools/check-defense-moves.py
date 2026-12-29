"""Verify a fixed 30 fps -DefenseMovesCheck run from Play Safety Practice."""
from pathlib import Path
import sys


def check(path):
    log = Path(path).read_text(errors="replace")
    frames = {}
    for line in log.splitlines():
        if "DefenseMove frame=" in line:
            fields = line.split("DefenseMove ")[1].split()
            row = {key: float(value) for key, value in (field.split("=") for field in fields)}
            frames[int(row["frame"])] = row
    assert 670 in frames, "Defensive controls check did not finish"
    assert "Fatal error" not in log and "Assertion failed:" not in log
    assert "Ensure condition failed" not in log
    assert "invalid solver response" not in log and "SOMA recovery unavailable" not in log
    if "SOMA contact channel connected" in log:
        bodies = [dict(field.split("=") for field in line.split("Independent SOMA ")[1].split())
                  for line in log.splitlines() if "Independent SOMA actor=" in line]
        assert {r["actor"] for r in bodies} >= {"8", "9"}
        assert any(int(r["tick"]) > 0 and r["pair"] == "1/8" and r["actor"] == "9"
                   for r in bodies), "Missed simultaneous recovery and tackle"
        assert any(r["rise"] == "1" for r in bodies)
        assert all(int(r["floor"]) >= 5 for r in bodies if int(r["rise"]) > 0)


    def move(frame, slot, action, phase):
        row = frames[frame]
        assert (row["user"], row["kind"], row["phase"]) == (slot, action, phase), row

    idle, left, back, right, dive, spin, hurdle = range(7)
    reading, flight, live = 1, 2, 3
    move(12, 9, idle, reading)  # Space snapped without spinning
    move(21, 9, left, reading)
    assert frames[30]["x"] - frames[15]["x"] > 1
    move(42, 9, spin, reading)
    move(70, 9, hurdle, reading)
    assert frames[70]["hip"] > 120
    move(108, 9, dive, reading)  # later ticks belong to the independent landing
    assert frames[120]["hip"] < 60 and frames[120]["y"] > frames[94]["y"] + 2
    assert frames[40]["camera"] < -.65 and frames[80]["camera"] > .65
    assert any(20 < frames[i]["yaw"] < 160 for i in range(40, 80))
    assert frames[147]["yaw"] == 180
    move(193, 8, dive, flight)
    assert frames[193]["air"]
    move(235, 9, spin, live)
    move(254, 9, dive, live)
    assert all(frames[i]["pair"] == 8 for i in (235, 254))
    move(286, 9, dive, reading)
    move(287, 9, dive, live)
    assert frames[287]["pair"] == 9 and frames[287]["tick"] > frames[286]["tick"]
    assert any(r["ball"] > .1 and r["lead"] < 0 and r["air"] and r["yaw"] < 180
               for i, r in frames.items() if 320 <= i < 360), "Missed the overthrown ball"
    assert frames[359]["camera"] > .65 and frames[385]["camera"] < -.65
    assert frames[400]["LB"]
    move(400, 9, right, reading)
    move(422, 9, back, reading)
    move(445, 9, spin, reading)
    move(466, 9, dive, reading)
    if "SOMA contact channel connected" in log:
        finished = [r for r in bodies if r["done"] == "1" and float(r["hip"]) > .78]
        assert {r["actor"] for r in finished} == {"8", "9"}, "Missing independent get-up"
        move(654, 8, spin, reading)
    print(f"{path} passed defensive moves, pursuit, receiver and ball crossings, and pick return")


if __name__ == "__main__":
    check(sys.argv[1])
