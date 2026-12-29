"""Measure steady sprint landmarks in Unreal against reserved side-view sprint shots.

Usage from the repository root, with numpy installed
  python3 tools/motion/benchmark.py path/to/log
  python3 tools/motion/benchmark.py art/MotionLab/Benchmark/UnrealSprint.csv --require-target

Uses Tracking.zip directly. --tracks accepts an extracted archive for development.
"""
import argparse
import csv
import hashlib
import json
from pathlib import Path
import tempfile
from types import SimpleNamespace
import zipfile

import numpy as np

import calibrate

ROOT = Path(__file__).resolve().parents[2]
LAB = ROOT / 'art/MotionLab'
HEADER = ROOT / 'Unreal/Rushyard/Source/Rushyard/StrideData.h'
RESERVE = 43179
START, STOP = 48, 143
PCK = .20
TARGET = .95
MIN_SCORE = .40
NAMES = ('shoulder', 'elbow', 'wrist', 'hip', 'knee', 'ankle', 'heel', 'toe')
JOINTS = [f'{side}_{j}' for j in NAMES for side in ('left', 'right')]
COLUMNS = ['step', 'phase', *[f'point{i}_{axis}_cm' for i in range(20) for axis in ('x','z')]]
SELECT = list(range(12)) + list(range(16,20))
MANIFEST = ['id','source','start','end','fps','frames','leg_cycles','frames_in_cycles','url']


def write_csv(path, columns, rows):
    with path.open('w', newline='') as f:
        w = csv.writer(f)
        w.writerow(columns)
        w.writerows(rows)


def unpack(archive, dest):
    """Only the safe, numeric inputs necessary for this analysis."""
    with zipfile.ZipFile(archive) as src:
        (dest / 'references.csv').write_bytes(src.read('references.csv'))
        for n in src.namelist():
            parts = n.split('/')
            if len(parts) != 3:
                continue
            tree, key, file = parts
            if tree not in ('raw', 'feet') or not key.startswith('dash-') or not key[5:].isdigit():
                continue
            if file in ('meta.json', 'joints-corrected.csv', 'joints.csv'):
                out = dest/tree/key/file
                out.parent.mkdir(parents=True, exist_ok=True)
                out.write_bytes(src.read(n))


def normalize(points):
    """Subtract pelvis each frame. One median torso length per clip, without rotation or warping."""
    mid = points[:, 6:8].mean(1)
    torso = np.linalg.norm(points[:, :2].mean(1) - mid, axis=1)
    size = np.nanmedian(torso)
    if not np.isfinite(size) or size <= 0:
        raise ValueError('Missing shoulders or degenerate torso')
    return (points-mid[:, None])/size, float(size)


def landmarks(raw, feet):
    j = calibrate.load(raw/'joints-corrected.csv', 17)
    q = calibrate.load(feet/'joints.csv', 26)
    body = j[:, 5:, :2].copy()
    body[j[:, 5:, 2] < MIN_SCORE] = np.nan
    body, size = normalize(body)
    mid = j[:, 11:13, :2].mean(1)
    # HALPE and COCO can independently flip left and right. Match by ankles
    # as one permutation, never assign both heels to the same shoe.
    a, b = j[:, 15:17, :2], q[:, 15:17, :2]
    direct = np.linalg.norm(a-b,axis=-1).sum(1)
    reverse = np.linalg.norm(a-b[:, ::-1],axis=-1).sum(1)
    slots = np.where((direct <= reverse)[:,None], [0,1], [1,0])
    f = np.arange(len(j))[:,None]
    ankle, heel, big, small = [q[f,slots+i] for i in (15,24,20,22)]
    ok = (ankle[:,:,2] >= MIN_SCORE) & (j[:,15:17,2] >= MIN_SCORE)
    ok &= np.linalg.norm(ankle[:,:,:2]-a,axis=-1) <= .30*size
    rear = (heel[:,:,:2]-mid[:,None])/size
    front = ((big[:,:,:2]+small[:,:,:2])*.5-mid[:,None])/size
    rear[~ok | (heel[:,:,2]<MIN_SCORE)] = np.nan
    front[~ok | (np.minimum(big[:,:,2],small[:,:,2])<MIN_SCORE)] = np.nan
    result = np.concatenate((body,rear,front),axis=1)
    result[np.min(j[:,11:13,2], axis=1)<MIN_SCORE] = np.nan
    result[:,:,1] *= -1
    return result


def reference(data, dest, development=False):
    with (data/'references.csv').open() as f:
        shots = sorted((r for r in csv.DictReader(f) if r['file']=='dash.mp4'), key=lambda r:int(r['start']))
    planned = {f"dash-{int(r['start']):06d}" for r in shots}
    if len(shots)!=46 or len(planned)!=len(shots):
        raise ValueError('Expected the 46 unique sprint shots in Tracking.zip')
    for folder in ['raw','feet']:
        if {d.name for d in (data/folder).glob('dash-*')} != planned:
            raise ValueError(f'Unexpected or missing tracks in {folder}')
    training, holdout, held_points, durations, phases, sources = [],[],[],[],[],[]
    end = -1
    for row in shots:
        start = int(row['start'])
        if start <= end:
            raise ValueError('Overlapping reference windows')
        end = int(row['end'])
        key = f'dash-{start:06d}'
        raw,feet = data/'raw'/key, data/'feet'/key
        meta = json.loads((raw/'meta.json').read_text())
        if (meta['source'],meta['start'],meta['end']) != ('dash.mp4',start,end+1):
            raise ValueError(f'Metadata mismatch at {key}')
        cycles = []
        calibrate.collect(raw,feet,cycles)
        used = set()
        held = start>=RESERVE
        if held != development:
            xy = landmarks(raw, feet)
        for side, indices, progress, duration in cycles:
            used.update(indices)
            if held != development:
                durations.append(duration)
                # Pool both limbs at each limb's own observed gait phase.
                held_points.extend(xy[indices,side::2])
                phases.extend(progress)
                sources.extend((key,start+int(i),side) for i in indices)
        (holdout if held else training).append([key,row['file'],start,end,meta['fps'],end-start+1,
                                               len(cycles),len(used),row['url']])
    for name, rows in [('training',training), ('holdout',holdout)]:
        write_csv(dest/(name+'.csv'), MANIFEST, rows)
    held_points = np.array(held_points)
    phases = np.array(phases)
    if len(holdout)!=10 or len(set(s[0] for s in sources))<5:
        raise ValueError('Too few independent shots support this comparison')
    split = training if development else holdout
    summary = dict(total_frames=sum(s[5] for s in split), shots=len(split),
                   measured_frames=sum(s[7] for s in split), leg_cycles=len(durations),
                   leg_observations=len(phases), median_stride_seconds=float(np.median(durations)),
                   training_windows=len(training), training_cycles=sum(s[6] for s in training),
                   scored_landmarks=int(np.isfinite(held_points[:,:,0]).sum()),
                   possible_landmarks=int(held_points.shape[0]*len(NAMES)))
    return phases, held_points, sources, summary


def curve(phase, points, query):
    # Match phases with a fixed radius, identical to the existing calibration.
    # No nearest-pose search or adjustment based on any Unreal output.
    ref, counts = [], []
    for t in query:
        local = points[np.abs((phase-t+.5)%1-.5)<.028]
        support = np.isfinite(local[:,:,0]).sum(0)
        if support.min()<10:
            raise ValueError(f'Insufficient observations near phase {t:.3f}, counts {support}')
        ref.append(np.nanmedian(local,axis=0))
        counts.append(support)
    return np.array(ref), np.array(counts)


def read_engine(path):
    if path.suffix.lower() == '.csv':
        with path.open() as f:
            reader = csv.reader(f)
            if next(reader)!=COLUMNS:
                raise ValueError('Unknown capture layout')
            rows = list(reader)
    else:
        with path.open(errors='replace') as f:
            rows = [line.split('LabPose2D,',1)[1].strip().split(',') for line in f if 'LabPose2D,' in line]
    rows = np.array(rows,float)
    if rows.shape not in ((STOP,len(COLUMNS)), (STOP+1,len(COLUMNS))) or not np.isfinite(rows).all():
        raise ValueError(f'Incomplete sprint capture {rows.shape}. Require steps 0..142 and 20 x,z pairs')
    if not np.array_equal(rows[:,0],np.arange(len(rows))):
        raise ValueError('Duplicate, missing or shuffled Unreal steps')
    if np.any((rows[:,1]<0)|(rows[:,1]>=1)):
        raise ValueError('Invalid stride phase')
    delta = np.diff(rows[START:STOP,1])%1
    if (delta<.02).any() or (delta>.065).any():
        raise ValueError('Discontinuous steady sprint phase')
    return rows[:STOP]


def stats(error):
    if not np.isfinite(error).all() or error.ndim!=2 or error.shape[1]!=16:
        raise ValueError('One or more simulated landmark distances are invalid')
    frames = (error<=PCK).all(1)
    return dict(steps=len(error), frames_pass=int(frames.sum()), frame_rate=float(frames.mean()),
                target_met=bool(frames.mean()>=TARGET), frame_rate_10=float((error<=.10).all(1).mean()),
                pck20=float((error<=PCK).mean()),pck10=float((error<=.10).mean()),
                mean_distance=float(error.mean()), p95_distance=float(np.percentile(error,95)))


def individual(engine, phase, target, sources, dest):
    """Secondary result against individual observations, exposing reference variability."""
    p, points = engine
    order = np.argsort(p)
    sorted_p = p[order]
    sim = np.empty_like(target)
    for side in [0,1]:
        mask = np.array([s[2]==side for s in sources])
        for j in range(len(NAMES)):
            for k in range(2):
                sim[mask,j,k] = np.interp(phase[mask]-side*.5,sorted_p,points[order,2*j+side,k],period=1)
    errors = np.linalg.norm(sim-target,axis=2)
    ok = np.isfinite(errors)
    full, partial = {}, {}
    for i,(key,frame,side) in enumerate(sources):
        item = full.setdefault((key,frame),np.full(16,np.nan))
        item[side::2] = errors[i]
    complete = np.array(list(full.values()))
    complete = complete[np.isfinite(complete).all(1)]
    for key, values in full.items():
        partial[key] = [round(v,6) if np.isfinite(v) else '' for v in values]
    write_csv(dest/'source_errors.csv', ['shot','source_frame',*JOINTS],
              [[*key,*partial[key]] for key in sorted(partial)])
    return dict(frames_with_all_16=len(complete),
                complete_frames_pass=int((complete<=PCK).all(1).sum()),
                pck20=float((errors[ok]<=PCK).mean()), pck10=float((errors[ok]<=.10).mean()))


def evaluate(args):
    if args.development:
        args.out = args.out / "Development"
    args.out.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory() as temp:
        temp = Path(temp)
        if not args.tracks:
            unpack(LAB/'Tracking.zip',temp)
        data = args.tracks or temp
        # Refit and compare with the active source to prevent reporting the
        # old all-shot curve as a held-out evaluation.
        train_header = temp/'StrideData.h'
        calibrate.build(SimpleNamespace(raw=data/'raw',feet=data/'feet',art=temp,
                                        header=train_header,holdout_from=RESERVE))
        if train_header.read_bytes()!=args.header.read_bytes():
            raise ValueError('Active stride header differs from the 36-shot split. Refit with --holdout-from 43179.')
        digest = hashlib.sha256(train_header.read_bytes()).hexdigest()
        phase, observations, sources, coverage = reference(data,args.out,args.development)
    capture = read_engine(args.capture)
    write_csv(args.out/'UnrealSprint.csv',COLUMNS,[[int(r[0]),*r[1:]] for r in capture])
    p = capture[START:,1]
    xy = capture[START:,2:].reshape(-1,20,2)[:,SELECT]
    sim, scale = normalize(xy)
    expected = np.empty_like(sim)
    support = np.empty(sim.shape[:2],int)
    for s in [0,1]:
        expected[:,s::2], support[:,s::2] = curve(phase,observations,(p+s*.5)%1)
    error = np.linalg.norm(sim-expected,axis=-1)
    report = stats(error)
    report.update(target=TARGET,tolerance=PCK,step_range=[START,STOP-1],header_sha256=digest,
                  coverage=coverage, body_scale_cm=scale, minimum_support=int(support.min()),
                  unreal_stride_seconds=float(1/(60*np.mean(np.diff(p)%1))),
                  comparison='Unreal X,Z side projection vs shot medians by leg phase',
                  split='development' if args.development else 'retrospective holdout',
                  individual=individual((p,sim),phase,observations,sources,args.out))
    report['joints'] = {}
    for i,key in enumerate(NAMES):
        values = error[:,2*i:2*i+2]
        report['joints'][key] = dict(pck20=float((values<=PCK).mean()),pck10=float((values<=.1).mean()),
            mean=float(values.mean()),p95=float(np.percentile(values,95)),
            measured=int(np.isfinite(observations[:,i,0]).sum()))
    write_csv(args.out/'step_errors.csv', ['step','phase','pass','worst_joint',*JOINTS],
              [[START+i,p[i],int(row.max()<=PCK),JOINTS[row.argmax()],*np.round(row,6)] for i,row in enumerate(error)])
    write_csv(args.out/'projection.csv',['step','phase','joint','engine_x','engine_z','reference_x','reference_z','distance','support'],
              [[START+i,p[i],name,*np.round([*sim[i,j],*expected[i,j],error[i,j]],6),support[i,j]]
               for i in range(len(p)) for j,name in enumerate(JOINTS)])
    (args.out/'result.json').write_text(json.dumps(report,indent=2,allow_nan=False)+'\n')
    print(json.dumps(report,indent=2))
    if args.require_target and not report['target_met']:
        raise SystemExit(1)


if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('capture',type=Path)
    cli.add_argument('--tracks',type=Path)
    cli.add_argument('--header',type=Path,default=HEADER)
    cli.add_argument('--out',type=Path,default=LAB/'Benchmark')
    cli.add_argument('--development',action='store_true', help='Diagnostic projection against training shots only')
    cli.add_argument('--require-target',action='store_true')
    evaluate(cli.parse_args())
