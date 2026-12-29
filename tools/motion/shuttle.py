"""Measure projected body compression at seven annotated changes of direction.

Run on the extracted ShuttleTracks.zip directory, or a fresh side.csv manifest
plus the corresponding body/ and soles/ tracking directories. Requires NumPy.
"""
import argparse
import csv
import json
from pathlib import Path
import zipfile

import numpy as np

from calibrate import load

# First visible outside contact, estimated release (exclusive), cut toward
# screen right (+1) or left (-1), last reliable identity, review note.
# Read directly from numbered side-camera frames. Do not auto-relabel by
# centering on the lowest measured hip, which would bias the compression.
PLANTS = {
    32830:(32862,32866,-1,32950,'Front view, cross-step out of the plant'),
    33064:(33094,33101,1,33150,'Rear view, low reach near the cone'),
    33318:(33330,33334,1,33440,'Short first outside plant before a second push'),
    33550:(33559,33566,1,33657,'Rear view, red shoes, visible push-off'),
    33810:(33847,33850,-1,33929,'Oblique turn upfield. Track switches at frame 33930'),
    34009:(34048,34056,-1,34127,'Front view, deep plant and crossover'),
    34254:(34270,34277,1,34364,'Rear view, shoes overlap approaching the plant'),
}


def csv_bytes(header, rows):
    import io
    stream = io.StringIO()
    writer = csv.writer(stream,lineterminator='\n')
    writer.writerow(header)
    writer.writerows(rows)
    return stream.getvalue().encode()


def summarize(source):
    with (source/'side.csv').open() as f:
        index = list(csv.DictReader(f))
    if sorted(int(r['start']) for r in index)!=sorted(PLANTS):
        raise ValueError('Incorrect or missing shuttle windows')
    events, rows, files = [], [], ['side.csv']
    raw_count = 0
    sole_coverage = 0
    for row in index:
        start,end = int(row['start']),int(row['end'])
        plant, release, direction, final, note = PLANTS[start]
        n = final-start+1
        key = f'rb-{start:06d}'
        for tree in ('body','soles'):
            base = source/tree/key
            meta = json.loads((base/'meta.json').read_text())
            if (meta['source'],meta['start'],meta['end'],meta['frames'])!=('rb.mp4',start,end+1,end+1-start):
                raise ValueError('Window mismatch in '+key)
            if meta['missing_frames']:
                raise ValueError('Untracked frames in '+key)
            files.extend([f'{tree}/{key}/{file}' for file in ['meta.json','joints.csv']])
        files.append('body/'+key+'/boxes.csv')
        raw_count+=end+1-start
        j = load(source/'body'/key/'joints.csv',17)[:n]
        q = load(source/'soles'/key/'joints.csv',26)[:n]
        if len(j)!=n or len(q)!=n:
            raise ValueError('Incomplete poses for '+key)
        fps = float(meta['fps'])
        shoulder = j[:,5:7,:2].mean(1)
        hip = j[:,11:13,:2].mean(1)
        base_ok = (j[:,[5,6,11,12],2]>=.40).all(1)
        scale = np.median(np.linalg.norm(shoulder[base_ok]-hip[base_ok],axis=1))
        lean = np.degrees(np.arctan2(shoulder[:,0]-hip[:,0],hip[:,1]-shoulder[:,1]))
        lean[~base_ok]=np.nan
        height = (j[:,15:17,1].max(1)-hip[:,1])/scale
        height[~(base_ok & (j[:,15:17,2]>=.40).all(1))] = np.nan
        foot_scores = (q[:,20:,2]>=.40).sum(1)
        sole_coverage+=int(foot_scores.sum())
        for i in range(n):
            f = start+i
            rows.append([key,f,round((f-plant)/fps,5),int(plant<=f<release),
                         round(height[i],5) if np.isfinite(height[i]) else '',
                         round(lean[i],3) if np.isfinite(lean[i]) else '',foot_scores[i]])
        phases = [slice(plant-8-start,plant-3-start),slice(plant-start,release-start),
                  slice(release+7-start,release+12-start)]
        def values(x):
            if any(np.isfinite(x[p]).sum()<2 for p in phases):
                raise ValueError('Insufficient measurements in '+key)
            return [round(float(np.nanmedian(x[p])),5) for p in phases]
        events.append([key,final,plant,release,round((release-plant)/fps,5),direction,
                       *values(height),*values(direction*lean),note])
    a = np.array([evt[4:12] for evt in events],float)
    median = lambda v:round(float(np.median(v)),5)
    result = dict(windows=len(index),raw_frames=raw_count,identity_filtered_frames=len(rows),
                  reliable_foot_points=sole_coverage,total_foot_points=len(rows)*6,
                  support_s=median(a[:,0]),support_range_s=[float(min(a[:,0])),float(max(a[:,0]))],
                  hip_lowering_torsos=median(a[:,2]-a[:,3]),
                  hip_recovery_torsos=median(a[:,4]-a[:,3]),
                  signed_trunk_angles_deg=[median(a[:,i]) for i in range(5,8)],
                  note='Approximate visible shoe contacts in monocular footage. Trunk sign aligned toward intended cut. See README.txt.')
    products = {
        'cuts.csv':csv_bytes('window last_usable plant_frame release_frame seconds sign approach_height plant_height exit_height approach_deg plant_deg exit_deg note'.split(),events),
        'samples.csv':csv_bytes('window frame seconds_from_plant planted hip_height_torsos lean_screen_deg foot_points_above_threshold'.split(),rows),
        'summary.json':(json.dumps(result,indent=2,allow_nan=False)+'\n').encode(),
        'README.txt':__doc__.encode()+b"""
The source is indexed by URL in side.csv. This archive contains numeric
measurements only. Original frame numbers are zero based and end inclusive.
The 800 raw frames include 11 after an identity change at frame 33930.
Retain those 11 for inspection only. Samples and summaries exclude them.

One outside-foot contact was annotated per sequence. It extends from the
estimated first visible plant to the release frame, exclusive. The labels
have at least one frame of uncertainty. Neither ground force nor cleat
binding is observable. The turn at 33847 is an oblique cut into the field.
The event sign is +1 toward screen right or -1 toward screen left.

Use the vertical image distance from the hip midpoint to the lower ankle
divided by median projected shoulder-to-hip length per shot. The lower
ankle may switch sides. Require both hips, shoulders and ankles to score
at least 0.40. Trunk angles follow the hip-to-shoulder vector from upright
and are signed toward screen right in samples.csv and toward the turn in
cuts.csv. Camera angle and zoom affect both measurements.

Approach uses plant minus 8 through minus 4. Exit uses release plus 7
through plus 11. Each window uses its own median. The final compression
is the median paired drop from approach to plant. This is a game tuning
reference. It does not infer physical distance or measure accuracy.

body/ contains 17 landmarks, detector boxes and metadata. soles/ carries
26 landmarks on those boxes. Six heel and toe scores per frame support
a visibility count only. Contact boundaries were assessed visually.
""",
    }
    return files, products, result


def run(source,out):
    files,products,result = summarize(source)
    out.mkdir(parents=True,exist_ok=True)
    with zipfile.ZipFile(out/'ShuttleTracks.zip','w',zipfile.ZIP_DEFLATED) as archive:
        for name in files:
            archive.write(source/name,name)
        for name,data in products.items():
            archive.writestr(name,data)
    (out/'ShuttleCuts.csv').write_bytes(products['cuts.csv'])
    (out/'ShuttleSummary.json').write_bytes(products['summary.json'])
    print(json.dumps(result,indent=2))


if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('source',type=Path)
    cli.add_argument('--out',type=Path,default=Path('art/MotionLab'))
    args=cli.parse_args()
    run(args.source,args.out)
