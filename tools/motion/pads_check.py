"""Audit the four torso/head spheres on each contact pair in a full capture."""
import argparse
import csv
import json
import math
from pathlib import Path
from statistics import mean


def read(path):
    rows = {}
    for line in path.read_text(errors='replace').splitlines():
        if 'LabPads,' not in line:
            continue
        drill, frame, defender, before, after, shift = line.split('LabPads,')[1].split(',')
        key = (int(drill), int(frame), int(defender))
        values = tuple(map(float, (before, after, shift)))
        if key in rows or not 0 <= key[1] < 143 or not 7 <= key[2] < 14:
            raise ValueError(f'Bad pair sample {key}')
        if any(not math.isfinite(x) or x < 0 for x in values) or values[2] > 81.01:
            raise ValueError(f'Invalid overlap or separation at {key}')
        rows[key] = values
    if not {6, 12, 13, 14, 15, 16, 17, 18} <= {k[0] for k in rows}:
        raise ValueError('Missing drills')
    return rows


def stats(rows):
    before, after, shift = zip(*rows.values())
    return dict(pair_steps=len(rows), mean_before_cm=round(mean(before), 3),
                mean_after_cm=round(mean(after), 3), worst_before_cm=max(before),
                worst_after_cm=max(after), max_shift_cm=max(shift),
                over_5cm_after=sum(x > 5 for x in after),
                worst_after_drill_step_defender=max(rows, key=lambda k: rows[k][1]))


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('log', type=Path)
    cli.add_argument('--compare', type=Path)
    args = cli.parse_args()
    rows = read(args.log)
    if args.compare and rows != read(args.compare):
        raise ValueError('Contact readings diverged between captures')
    summary = stats(rows)
    if summary['mean_after_cm'] >= summary['mean_before_cm']:
        raise ValueError('Separation did not reduce average penetration')
    out = Path('art/MotionLab')
    report = dict(scope='Maximum overlap of four proxy spheres per paired defender and step, before and after horizontal correction. Excludes limbs, clothing and unpaired frames.',
                  total=summary, matched_other_capture=bool(args.compare),
                  drills={d:stats({k:v for k,v in rows.items() if k[0]==d})
                          for d in sorted(set(k[0] for k in rows))})
    (out/'PadAudit.json').write_text(json.dumps(report, indent=2)+'\n')
    with (out/'PadReadings.csv').open('w', newline='') as f:
        table = csv.writer(f)
        table.writerow('drill step defender before_cm after_cm shift_cm'.split())
        table.writerows((*k, *v) for k,v in sorted(rows.items()))
    print(summary)
