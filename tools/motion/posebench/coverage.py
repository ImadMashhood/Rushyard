"""Build an offline report from a packaged -YardThrowsCheck -CatchGrid log."""
import json
import math
from pathlib import Path
import sys

root = Path(__file__).resolve().parents[3]
data = {}
for line in Path(sys.argv[1]).read_text(errors="ignore").splitlines():
    if "WindowTest " not in line:
        continue
    idx, actual, *gaps = line.split("WindowTest ")[1].split()
    i = int(idx)
    if i != int(actual) or i in data:
        raise ValueError(f"Duplicate or mismatched test {idx} / {actual}")
    row = [round(float(n)*100, 2) for n in gaps]
    if len(row)!=4 or not all(math.isfinite(n) and n>=0 for n in row):
        raise ValueError(f"Invalid distances for test {idx}")
    data[i] = row
if set(data)!=set(range(360)):
    raise ValueError(f"Expected 360 cases, got {len(data)}")

template = Path(__file__).with_name("coverage.html").read_text()
(root/"docs/catch-coverage.html").write_text(template.replace("/*data*/[]", json.dumps([data[i] for i in range(360)])))
print("Maximum glove distance, minimum helmet and chest distances in cm",
      max(max(r[:2]) for r in data.values()), min(r[2] for r in data.values()), min(r[3] for r in data.values()))
