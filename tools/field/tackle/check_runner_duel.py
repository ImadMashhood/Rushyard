"""Play seven solo defense approaches through the packaged Unreal drill."""
import re
from check_steering import simulate

# Name, lateral separation, defender dive tick, expected runner move and side.
CASES = [
    ('zero', 0, -1, (1, -1)),
    ('left', -.93, -1, (5, 1)),
    ('right', .93, -1, (5, -1)),
    ('close', .13, 44, (1, -1)),
    ('middle', 0, 42, (1, -1)),
    ('open', 3.8, -1, None),
    ('low', .6, 37, (5, -1)),
]


def check(case, log):
    tag, lane, dive, expected = case
    assert 'SOMA contact channel connected' in log and 'invalid solver response' not in log, tag
    moves = re.findall(r'RunnerMove frame=(\d+) kind=(\d+) side=(-?\d+) seen=(\d+) now=(\d+)', log)
    assert len(moves) == int(expected is not None), (tag, moves)
    if expected:
        frame, kind, side, seen, now = map(int, moves[0])
        assert (kind, side) == expected and seen < now, (tag, moves)
    assert ('DuelMove actor=1 kind=4' in log) == (dive >= 0), tag
    result = re.search(r'DuelResult result=(\d+) seat=1', log)
    assert result and result[1] in ('1', '5'), tag
    print(tag, 'tackle' if result[1] == '1' else 'touchdown')
    return int(result[1])


if __name__ == '__main__':
    results = {}
    for case in CASES:
        name, offset, start, _ = case
        _, output = simulate(name, '-nullrhi', '-YardWindowTest', '-DuelTest=2',
                             f'-RunnerLane={offset}', f'-RunnerDive={start}')
        results[name] = check(case, output)
    assert results['open'] == 5
    assert 1 in (results['close'], results['middle'], results['low'])
