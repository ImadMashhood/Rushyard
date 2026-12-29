"""Build the offline contact and skill viewer from 60 Hz Unreal telemetry.

python3 tools/motion/field_tests.py /tmp/rymotion/audit4.log
Use the capture log to regenerate after changes to the practice sequence.
"""
import argparse
import json
import math
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TITLES = [
    ('Sprint brake', 'Check the last two steps before the stop. Watch for the hips sinking as the runner cuts left.'),
    ('Pocket slide', 'Follow the quarterback’s shoulders as the feet move back, across and upfield.'),
    ('Spin', 'Watch the planted foot, then check that the ball stays tucked as the shoulders come around.'),
    ('Hurdle', 'Look for the leading knee, the trailing cleat and the first loaded step after landing.'),
    ('Stiff arm', 'Follow the free hand as the defender approaches. Check whether the feet carry the runner through contact.'),
    ('Pass protection', 'Watch the blocker’s hands and the rusher’s outside shoulder as they engage, separate and meet again.'),
    ('Wrap escape', 'Pause at step 36 and step through the spin. Watch for overlap around the hips at steps 38–44 as the grip releases.'),
    ('Assisted tackle', 'The second defender starts from a staged approach. Check for body overlap through the fall at steps 48–84.'),
    ('After the whistle', 'Follow the release of the original grip, then step through both post-play actions.'),
    ('Pressured pass', 'Watch the quarterback’s throwing arm as the defender closes. The release follows the first grip by one simulation step.'),
    ('Injury', 'Check the hit, fall and protective pose. Compare the angled hit with the recovery sequence in drill 18.'),
    ('Recovery', 'Watch the timing window after contact and the change in posture as the treatment takes effect.'),
]
KEYS = 'phase lead help block spin hurdle shove injury treated passing release late second hit stumble timing'.split()

# The first two drills drive velocity directly in LabDrills.inl. Mark their
# input changes separately from transitions observed in Drive.
INTENT = {
    7: {0: 'Jog', 16: 'Accelerate', 58: 'Brake', 69: 'Stop', 84: 'Cut left'},
    8: {0: 'Drop back', 43: 'Slide right', 83: 'Step up'},
}


def cues(number, rows):
    if number in INTENT:
        return list(INTENT[number].items())
    changes = [(0, 'Snap' if number in (12, 16) else 'Handoff')]
    for step in range(1, 143):
        now, prev = rows[step], rows[step - 1]
        start = lambda key: now[key] > 0 and prev[key] <= 0
        end = lambda key: now[key] <= 0 and prev[key] > 0
        events = []
        if start('block'):
            events.append('Pads engage')
        if end('block'):
            events.append('Pads separate')
        if start('lead'):
            events.append('First grip')
        if start('help'):
            events.append('Second grip')
        if start('spin'):
            events.append('Spin begins')
        if start('hurdle'):
            events.append('Hurdle begins')
        if start('shove'):
            events.append('Arm extends')
        if start('stumble'):
            events.append('Grip broken')
        if end('stumble'):
            events.append('Stride recovers')
        if end('spin'):
            events.append('Spin ends')
        if end('hurdle'):
            events.append('Hurdle ends')
        if end('shove'):
            events.append('Arm returns')
        if start('passing'):
            events.append('Throw under pressure' if now['release'] else 'Throw begins')
        if end('passing'):
            events.append('Pass ends')
        if now['phase'] == 2 and prev['phase'] != 2:
            events.append('Whistle')
        if start('injury'):
            events.append('Injury')
        if start('late'):
            events.append('Post-play hit')
        if start('second'):
            events.append('Follow-up hit')
        if start('timing'):
            events.append('Recovery window')
        if start('treated'):
            events.append('Treatment succeeds')
        if events:
            changes.append((step, ' · '.join(events)))
    return changes


def read(path):
    states, soles = {}, {}
    with path.open(errors='replace') as fp:
        for line in fp:
            if 'LabState,' in line:
                index, kind, convert = states, 'LabState,', int
            elif 'LabSoles,' in line:
                index, kind, convert = soles, 'LabSoles,', float
            else:
                continue
            drill, step, *values = line.split(kind, 1)[1].strip().split(',')
            key = int(drill), int(step)
            if key[0] <= 6:
                continue
            if key in index or not (7 <= key[0] <= 18 and 0 <= key[1] <= 142):
                raise ValueError(f'Unexpected {kind} sample {key}')
            nums = list(map(convert, values))
            if len(nums) != (16 if index is states else 4) or not all(map(math.isfinite, nums)):
                raise ValueError(line)
            index[key] = dict(zip(KEYS, nums)) if index is states else nums
    if len(states) != 1716 or len(soles) != 1716:
        raise ValueError(f'Need all 1716 samples of each series, got {len(states)} states and {len(soles)} heights')
    data = []
    for n, (name, note) in enumerate(TITLES, 7):
        rows = [states[n, i] for i in range(143)]
        frames = []
        for i in range(0, 143, 2):
            state = rows[i]
            status = ['Ready', 'Live', 'Whistle', 'Final'][state['phase']]
            if state['phase'] == 1:
                if state['help'] >= 7:
                    status = 'Two grips'
                elif state['lead'] >= 7:
                    status = 'Wrapped'
                elif state['block'] >= 7:
                    status = 'Blocking'
                elif state['passing']:
                    status = 'Pass'
            if state['timing']:
                status = 'Timing'
            elif state['treated']:
                status = 'Treated'
            frames.append([status, *[round(v, 5) for v in soles[n, i]]])
        data.append(dict(name=name, note=note, events=cues(n, rows), frames=frames))
    return data


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('log', type=Path)
    parser.add_argument('--out', type=Path, default=ROOT / 'docs/field-tests.html')
    args = parser.parse_args()
    series = read(args.log)
    source = Path(__file__).with_suffix('.html').read_text()
    args.out.write_text(source.replace('__DATA__', json.dumps(series, separators=(',', ':'), allow_nan=False)))
    print(f'{args.out} • 12 drills • 864 frames • {sum(len(s["events"]) for s in series)} cues')
