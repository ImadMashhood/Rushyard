"""Check recorded post-IK expression and kick motion, independent of source curves."""
import argparse
import hashlib
import json
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]


def recording(folder, number, expected=None):
    """Return centimetres in the reviewer's coordinates, with the ball separate."""
    prefix = folder / f'{number-1:03d}'
    _, title, size = prefix.with_suffix('.txt').read_text().split('\t')
    if expected is not None and expected != title:
        raise ValueError(f'RY{number:03} expected {expected}, found {title}. Recapture the current build.')
    count = int(size)
    raw = np.fromfile(prefix.with_suffix('.bin'), np.float32).reshape(-1, 7+count*364)
    if not np.isfinite(raw).all():
        raise ValueError(f'RY{number:03} contains non-finite joint data')
    poses = raw[:, 7:].reshape(len(raw), count, 52, 7)
    return raw[:, :3]*100, poses[:, :, :21, :3]*100


def norm(dx):
    return np.linalg.norm(dx, axis=-1)


def inspect(folder, cache=None):
    manifest = json.loads((ROOT/'art/MotionLab/Expressions.json').read_text())
    numbers = [*range(12, 21), *range(42, 53), *range(67, 78), *range(92, 102), *range(142, 148)]
    if set(manifest) != {f'RY{i:03}' for i in numbers}:
        raise ValueError('Missing gesture or kick track')
    hashes = {}
    bvh = set()
    strides = []
    held = []
    releases = 0
    steps = [[], []]
    for key, entry in manifest.items():
        number = int(key[2:])
        source = np.asarray(entry['frames'])
        if not np.isfinite(source).all():
            raise ValueError(f'{key} has non-finite source data')
        if number < 142:
            extent = entry['last'] - entry['first'] + 1
            if source.shape != (extent, 77, 3) or not (29 < entry['rate'] <= 60):
                raise ValueError(f'{key} expected a full native-rate football take')
            if not np.any(source[..., 2] > .35):
                raise ValueError(f'{key} missing source detections')
        elif source.shape[1:] != (21, 3) or not np.all(source[..., 2]) or entry['rate'] != 30:
            raise ValueError(f'{key} has an invalid kick reference')
        roles = [entry]
        while roles:
            role = roles.pop()
            roles.extend(role[m] for m in ('partner', 'support') if m in role)
            if 'track' in role:
                name = role['track']
                family = 'field' if name == 'carrier' else 'expression'
                path = ROOT/'Training/references'/family/(name+'.npz')
                if name not in hashes:
                    hashes[name] = hashlib.sha256(path.read_bytes()).hexdigest()
                if hashes[name] != role['sha256']:
                    raise ValueError(f'{key} unexpected GEM-X digest for {name}')
                with np.load(path) as data:
                    start = role['first'] - data['ids'][0]
                    stop = role['last'] - data['ids'][0] + 1
                    if not np.array_equal(data['ids'][start:stop], np.arange(role['first'], role['last']+1)):
                        raise ValueError(f'{key} missing source frames in {name}')
                    if role is entry:
                        # The overlay must show the observed markers from the
                        # same pixels and frames as the runtime's tracked fit.
                        markers = data['observed'][0, start:stop].astype(float).round(3)
                        if not np.array_equal(source, markers):
                            raise ValueError(f'{key} source overlay differs from {name}')
            else:
                bvh.add(role['clip'])
                if hashes.setdefault(role['clip'], role['sha256']) != role['sha256']:
                    raise ValueError(f'{key} inconsistent source digest')
        ball, poses = recording(folder, number, entry.get('title'))
        lead = poses[:, 0]
        begin, end = entry['startAt'], entry['endAt']
        if not 0 <= begin < end < len(lead):
            raise ValueError(f'{key} source extent exceeds performance')
        if number < 42 or 92 <= number < 142:
            # A coarse separation gate only. The contact rig also accounts
            # for the hand, fingers and orientation of the ellipsoid.
            action = entry.get('ball', 'Carry')
            release_at = {'Spike': .32, 'Drop': .126, 'Toss': .29}
            release = begin + int((end-begin)*release_at.get(action, 1))
            wrist = norm(lead[:, 11:13] - ball[:, None, :]).min(axis=1)
            held.append(wrist[begin:release].max())
            if held[-1] > 23:
                raise ValueError(f'{key} ball more than 23 cm from both wrists during hold')
            if action in release_at:
                if wrist[release:].max() < 60 or ball[release:, 2].min() > 20:
                    raise ValueError(f'{key} ball failed to separate and reach the turf after {action}')
                releases += 1
        if number < 42:
            # Ignore translation and measure both arms and both legs.
            limbs = lead[begin:end, [11, 12, 15, 16]]-lead[begin:end, :1]
            strides.append(np.rint(limbs*10).astype(np.int32).tobytes())
            continue
        if number < 142:
            # Include all partner joints in the discontinuity check. Measure
            # travel after entry, filtering out any heading initialization.
            feet = poses[:, :, 17:21]
            hands = poses[:, :, 11:13]
            if norm(np.diff(feet, axis=0)).max() > 18 or norm(np.diff(hands, axis=0)).max() > 22:
                raise ValueError(f'{key} abrupt foot or hand change in a stationary performance')
            start = 60 if number >= 92 else 12
            horizontal = feet[start:end, 0, :, :2]
            distance = norm(horizontal-horizontal[:1]).max()
            if distance < .1:
                raise ValueError(f'{key} feet remained stationary')
            steps[int(number >= 92)].append(distance)
            continue
        mark = entry['eventAt']
        if number < 146:
            gap = norm(lead[:, 20]-ball)
            if gap[mark] > 13 or abs(int(gap.argmin())-mark) > 1:
                raise ValueError(f'{key} boot misses strike, {gap[mark]:.1f} cm from ball center')
            print(f'{key} boot marker at strike {gap[mark]:.1f} cm from ball center')
        elif number == 146:
            contact = 90 + int(ball[90:105, 0].argmax())
            gap = norm(lead[contact, 11:13]-ball[contact]).min()
            if abs(contact-mark) > 1 or gap > 32:
                raise ValueError(f'{key} block at {contact}, nearest visible wrist {gap:.1f} cm away')
            print(f'{key} deflection at frame {contact}, nearest wrist {gap:.1f} cm from ball center')
        else:
            clearance = lead[mark-6:mark+7, 19:21, 2].min(axis=1).max()
            if clearance < 14 or (np.diff(ball[90:110, 0]) < 0).any():
                raise ValueError(f'{key} expected an airborne miss')
            print(f'{key} lower toe marker {clearance:.1f} cm above turf at peak')
    if len(set(strides)) != 9:
        raise ValueError('Duplicate flourish pose recordings')
    if cache:
        for clip in sorted(bvh):
            expected = hashes[clip]
            if hashlib.sha256((cache/(clip+'.bvh')).read_bytes()).hexdigest() != expected:
                raise ValueError(f'Unexpected BVH digest in {clip}')
    if releases != 6:
        raise ValueError(f'Expected six ball releases, found {releases}')
    print(f'{len(held)} carried moves, longest hold distance from a wrist {max(held):.1f} cm, {releases} releases')
    print(f'{len(hashes)} source files, {len(strides)} distinct running flourishes')
    for name, data in zip(['Reactions', 'Touchdowns'], steps):
        print(f'{name} · {len(data)} lead actors moved a foot, median {np.median(data):.1f} cm')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('film', type=Path, help='Path to controlled/Saved/Film')
    parser.add_argument('--cache', type=Path, help='Verify source BVH digests in this directory')
    args = parser.parse_args()
    inspect(args.film, args.cache)
