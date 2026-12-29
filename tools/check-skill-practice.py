"""Validate practice logs (-SkillCheck or -SeriesCheck -ContainCheck).

Run the launcher with -YardThrowsCheck -Covered and the selected check.
Pass --eight to this validator for the narrow practice launcher.
"""
import re
import sys
from pathlib import Path


def check_contain(log, per_side):
    assert 'Contain complete' in log
    mask = (1 << (2 * per_side)) - 1
    width, depth = (40, 16.5) if per_side == 8 else (160 / 3, 11.8)
    alignments, results = set(), {}
    for line in log.splitlines():
        if 'Align trial=' in line:
            row = dict(re.findall(r'(\w+)=([\d.]+)', line))
            assert int(row['active']) == int(row['visible']) == mask, line
            assert int(row['off']).bit_count() == int(row['def']).bit_count() == per_side, line
            assert abs(float(row['width']) - width) < .001, line
            assert abs(float(row['shell']) - depth) < .1, line
            alignments.add(int(row['trial']))
        elif 'Contain trial=' in line:
            row = dict(re.findall(r'(\w+)=(\d+)', line))
            assert int(row['result']) != 0, line
            results[int(row['trial'])] = int(row['result'])
    assert alignments == set(results) == set(range(8))
    # Track scoring separately. A well-blocked run should still be able to score.
    print(f'{per_side}v{per_side} sideline runs passed. {list(results.values()).count(5)}/8 touchdowns.')


def check_edges(log):
    assert 'Edge reps complete' in log
    rows = {}
    for line in log.splitlines():
        if 'Edge rep=' in line:
            values = dict(re.findall(r'(\w+)=([^ ]+)', line))
            assert values['connected'] == '1', line
            rows[int(values['rep']), int(values['frame'])] = values
    for i in range(6):
        first = rows[i, 100]
        assert int(first['seals']) >= 1, first
        assert int(first['carrier']) == (0 if i < 4 else 3), first
        if i < 2:
            assert float(first['qb'].split(',')[0]) * (-1 if not i else 1) > 5, first
        assert (i, 450) in rows
    assert rows[0, 1100]['tick'] == '-1' and rows[0, 1100]['call'] == '1'
    assert log.count('SOMA contact channel connected') >= 2
    assert any(int(rows[1, f]['tick']) > 0 for f in (185, 310, 450))
    print('Passed both rollouts, diagonal runs, handoffs, post-play retirement and reconnect.')


def check(log, per_side=7):
    assert 'SOMA worker ready' in log
    assert not re.search('invalid solver|recovery unavailable|invalid recovery rotation|fatal error', log, re.I)
    if 'Align trial=' in log:
        return check_contain(log, per_side)
    if 'Edge rep=' in log:
        return check_edges(log)
    assert 'Skill reps complete' in log
    rows = {}
    slots = range(2*per_side)
    expected = sum(1 << j for j in slots)
    for line in log.splitlines():
        if 'Skills test=' not in line:
            continue
        r = {k: int(v) for k, v in re.findall(r'(\w+)=(-?\d+)', line)}
        assert r['visible'] == r['active'] == expected, line
        assert r['offense'].bit_count() == r['defense'].bit_count() == per_side, line
        rows[r['test'], r['frame']] = r
    for t in range(14):
        assert (t, 210) in rows, t
        assert rows[t, 23]['phase'] == 0, t
    for base in (0, 10):
        for i, target in enumerate((1, 2, 6, 3)):
            r = rows[base+i, 105]
            assert r['target'] == r['user'] == target and r['phase'] == 2, r
    # Tab now switches to the nearest eligible teammate. With a stationary
    # ball and formation it alternates between the two closest defenders.
    chosen = [rows[t, f]['user'] for t, f in sorted(rows) if t == 4 and f <= (23 if per_side == 8 else 20)]
    assert set(chosen) <= (set(range(7,14)) | ({15} if per_side == 8 else set()))
    assert len(chosen) >= 4 and all(a != b for a,b in zip(chosen, chosen[1:]))
    assert chosen[2:] == chosen[:-2], chosen
    assert rows[6, 75]['carrier'] == 3 and rows[7, 75]['carrier'] == 0
    assert rows[7, 75]['phase'] == 3
    assert len(re.findall(r'Practice target=\d+ cpu=1', log)) == 2
    assert all(rows[0, 75]['moving'] & (1 << j) for j in (1, 2, 6))
    print(f'14 practice reps passed. {2*per_side} unique lineup slots, both input sets, '
          f'three routes, nearest defensive switches, CPU throws, handoff and QB scramble.')


if __name__ == '__main__':
    check(Path(sys.argv[1]).read_text(errors='replace'), 8 if '--eight' in sys.argv else 7)
