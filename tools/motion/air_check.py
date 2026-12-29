"""Check the visible pass and reception against palm targets from a LabAudit or LabFilm log."""
import argparse
import csv
import json
import math
from pathlib import Path

LAB = Path(__file__).resolve().parents[2] / 'art' / 'MotionLab'
N = 143
NAMES = ['ball','palm_l','palm_r','shoulder_l','shoulder_r','wrist_l','wrist_r']
COLS = ['drill','tick','phase','passing','carrier','travel_s','release_s','duration_s']
COLS += [name+'_'+axis+'_cm' for name in NAMES for axis in 'xyz']

def read(log):
    records = []
    with log.open(errors='replace') as handle:
        for line in handle:
            if 'LabAir,' not in line: continue
            nums = list(map(float,line.split('LabAir,',1)[1].split(',')))
            if len(nums)!=len(COLS) or not all(map(math.isfinite,nums)):
                raise ValueError('Invalid LabAir row '+line)
            idx = len(records)
            if nums[:2] != [idx//N+3,idx%N]:
                raise ValueError('Out of sequence at LabAir row '+str(idx))
            row = dict(zip(COLS,nums))
            for i,n in enumerate(NAMES):
                row[n] = nums[8+3*i:11+3*i]
            for arm in ('l','r'):
                row[arm+'_gap_cm'] = math.dist(row['ball'],row['palm_'+arm])
            row['hand_span_cm'] = math.dist(row['palm_l'],row['palm_r'])
            row['mean_wrist_above_shoulders_cm'] = sum(row['wrist_'+side][2]-row['shoulder_'+side][2] for side in ('l','r'))*.5
            records.append(row)
    if len(records)!=2*N: raise ValueError(f'Expected two complete drills, found {len(records)} steps')
    return records

def measure(rows):
    qb, wr = rows[:N], rows[N:]
    launch = [i for i,r in enumerate(qb) if r['passing'] and r['travel_s']<=r['release_s']]
    catch = next(i for i,r in enumerate(wr) if r['carrier']==2 and not r['passing'])
    end = launch[-1]
    if not wr[catch-1]['passing'] or not qb[end+1]['passing']:
        raise ValueError('No handoff from flight to carry or release to flight')
    sets = [q for q in qb[:launch[0]] if q['phase']==1][9:]
    start = max(max(r['l_gap_cm'],r['r_gap_cm']) for r in sets)
    load = max(qb[i]['r_gap_cm'] for i in launch)
    arrival = max(wr[catch]['l_gap_cm'],wr[catch]['r_gap_cm'])
    clear = qb[end+1]['r_gap_cm']
    band = json.loads((LAB/'air-calibration.json').read_text())['fit']['Mid']
    actual = wr[catch-1]['mean_wrist_above_shoulders_cm']
    def rounded(v): return round(v,3)
    return dict(
        simulation_steps=len(rows), release_last_held_tick=end, first_possession_tick=catch,
        grip_max_cm=rounded(start), throwing_hand_max_cm=rounded(load),
        first_flight_gap_cm=rounded(clear), reception_farthest_hand_cm=rounded(arrival),
        last_approach_wrist_cm=rounded(actual), middle_band_wrist_cm=rounded(band),
        absolute_middle_band_difference_cm=rounded(abs(actual-band)),
        checks=dict(grip_max_under_11cm=start<11, windup_max_under_9cm=load<9,
                    released_over_15cm=clear>15, possession_max_under_13cm=arrival<13),
        scope='Single standard right pass. Palm proxies to ball center, not full mesh contact. Wrist band is a calibration diagnostic, not independent accuracy.')

def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('log',type=Path)
    cli.add_argument('--out',type=Path,default=LAB)
    args = cli.parse_args()
    rows = read(args.log)
    report = measure(rows)
    args.out.mkdir(parents=True,exist_ok=True)
    (args.out/'AirAudit.json').write_text(json.dumps(report,indent=2)+'\n')
    with (args.out/'UnrealAir.csv').open('w',newline='') as f:
        writer = csv.DictWriter(f,COLS+['l_gap_cm','r_gap_cm','hand_span_cm','mean_wrist_above_shoulders_cm'],extrasaction='ignore')
        writer.writeheader()
        writer.writerows(rows)
    print(json.dumps(report,indent=2))
    if not all(report['checks'].values()): raise SystemExit('Palm target check failed')

if __name__ == '__main__': main()
