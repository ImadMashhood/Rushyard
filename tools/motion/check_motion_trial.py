"""Compare the standard and trial Linux games using isolated Unreal captures."""
import argparse
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

import numpy as np

from sequence_check import assess

ROOT = Path(__file__).resolve().parents[2]


def record(base, trial):
    launcher = ROOT / ('Play Motion Trial.sh' if trial else 'Play Rushyard.sh')
    for name, flags, done in [
        ('sprint', ['-MotionReview'], 'MotionReview complete'),
        ('pass', ['-Tape', '-CallCheck'], 'CallCheck complete failures=0'),
        ('eight', ['-NarrowEight', '-CallCheck'], 'CallCheck complete failures=0'),
        ('grid', ['-YardThrowsCheck', '-CatchGrid', '-FilmCatches'], 'Film catch saved 1023'),
        ('routes', ['-YardThrowsCheck'], 'Throwing FINAL'),
    ]:
        log = base / (name + '.log')
        with log.open('w') as output:
            subprocess.run([launcher, '-UseFixedTimeStep', '-FPS=60', '-nullrhi',
                            '-unattended', '-nosound', '-NoCrashDialog', '-stdout',
                            '-FullStdOutLogOutput', f'-UserDir={base/name}', *flags],
                           env={**os.environ, 'RUSH_MOTION_TRIAL': str(int(trial))},
                           cwd=ROOT, stdout=output, stderr=subprocess.STDOUT,
                           timeout=360, check=True)
        if done not in log.read_text():
            raise ValueError(f'Missing {done} in {log}')


def film(path, clip, frames, players):
    raw = np.fromfile(path / f'{clip:03d}.bin', '<f4').reshape(frames, 7+364*players)
    if not np.isfinite(raw).all():
        raise ValueError(f'Nonfinite motion in {clip}')
    body = raw[:, 7:].reshape(frames, players, 52, 7)
    return raw[:, :3]*100, body[:, 0, :21, :3]*100, body[:, 0, 51]


def measure(base):
    def folder(name):
        return base / name / 'Saved/Film'

    sprint = folder('sprint')
    for clip in [*range(1, 12), 148]:
        assess(sprint, clip, check=True)
    _, run, tags = film(sprint, 1, 432, 1)
    # Discard the first second. Y is lateral on this straight-line run.
    run, tags = run[60:], tags[60:]
    ankle = np.abs(run[:, 17:19, 1]-run[:, :1, 1])
    planted = ankle[tags[:, 1:3] > .5]
    if not planted.size:
        raise ValueError('No tagged sprint contacts')
    grid = folder('grid')
    subprocess.run([sys.executable, ROOT/'tools/motion/posebench/grip_audit.py', grid,
                    '--check-poses', '--require-complete'], check=True)
    lean = []
    for clip in (1006, 1018):
        ball, p, _ = film(grid, clip, 82, 1)
        v = p[37]
        lean.append((v[2, 1]-v[0, 1])*np.sign(ball[37, 1]-v[0, 1]))
    # RY901 contains a scheduled lob. Locate departure by sustained free flight.
    ball, _, _ = film(folder('pass'), 900, 197, 3)
    steps = np.linalg.norm(np.diff(ball, axis=0), axis=1)
    release = next(i for i in range(85, 115) if min(steps[i:i+4]) > 20)
    results = re.findall(r'Throwing result=(\d+) route=(\d+) type=(\d+) catch=(\d+)',
                         (base/'routes.log').read_text())
    if len(results) != 106:
        raise ValueError('Expected 106 route outcomes')
    print(f'{base.name} | planted ankle offset {np.median(planted):.2f} cm | '
          f'knee height p95 {np.percentile(run[:, 15:17, 2], 95):.2f} cm | '
          f'side gather chest offset {np.mean(lean):.2f} cm | '
          f'lob frame {release}, last held step {steps[release-1]:.2f} cm, '
          f'first free step {steps[release]:.2f} cm | '
          f'complete {sum(row[0]=="3" for row in results)}/106')
    return release, results


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--read', type=Path, help='Reuse a completed capture directory')
    args = parser.parse_args()
    work = args.read or Path(tempfile.mkdtemp(prefix='rushyard-trial-'))
    print(work, flush=True)
    reports = []
    for label in ('standard', 'trial'):
        path = work/label
        if not args.read:
            path.mkdir()
            record(path, label == 'trial')
        reports.append(measure(path))
    if reports[0] != reports[1]:
        raise SystemExit('Lob timing or individual route outcomes changed. Review the capture logs.')
