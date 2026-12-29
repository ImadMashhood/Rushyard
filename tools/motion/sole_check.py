"""Extract both sole probes at every simulated step of a -YardLabFilm capture."""
import csv
import math
import sys
from pathlib import Path


def extract(log, output, drills=6):
    data = []
    for line in log.read_text(errors="replace").splitlines():
        if "LabSoles," not in line:
            continue
        drill, step, *readings = line.split("LabSoles,", 1)[1].split(",")
        if (int(drill)-1, int(step)) != divmod(len(data), 143):
            raise ValueError(f"Unexpected step {drill}/{step} after {len(data)} rows")
        values = list(map(float, readings))
        if len(values) != 4 or not all(math.isfinite(x) for x in values):
            raise ValueError(line)
        data.append([int(drill), int(step), *values])
    # Presentation is sampled at even ticks 0 to 142, inclusive.
    if len(data) != drills * 143:
        raise ValueError(f"Incomplete capture, got {len(data)} of {drills*143} steps")
    for n in range(1, drills+1):
        low = min((min(v), t) for d, t, *v in data if d == n)
        print(f"Drill {n} minimum {low[0]:.4f} cm at step {low[1]}")
        if low[0] < -.001:
            raise ValueError(f"Sole crossed the turf in drill {n}")
    write(output, data[:6*143])
    if drills>6:
        write(output.with_name("FieldFeet.csv"), data[6*143:])


def write(output, data):
    with output.open("w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow("drill step left_heel_cm left_toe_cm right_heel_cm right_toe_cm".split())
        writer.writerows(data)


if __name__ == "__main__":
    extract(Path(sys.argv[1]), Path("art/MotionLab/UnrealFeet.csv"), 18 if "--all" in sys.argv else 6)
