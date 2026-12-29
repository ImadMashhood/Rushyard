"""Check a throwing practice -YardThrowsCheck -Covered -TwoDeep -PolishCheck log."""
import re
import sys
from pathlib import Path


def check(text):
    if 'Polish complete' not in text or 'SOMA worker ready' not in text:
        raise ValueError("Run the full eight cases with the local contact worker")
    if re.search('invalid solver|recovery unavailable|invalid recovery rotation', text, re.I):
        raise ValueError("A contact controller failed")
    pattern = re.compile(r'Polish test=(\d+) user=(\d+) runner=(\d+) y=(-?[.\d]+) call=(\d+) '
                         r'spill=(\d+) recovered=(-?\d+) friendly=(\d+) pile=(\d+)')
    start = 0
    cases = list(pattern.finditer(text))
    if [int(m[1]) for m in cases] != list(range(8)):
        raise ValueError('Expected each scripted result once')
    for m in cases:
        case, user, runner, y, call, loose, winner, friendly, pile = map(float, m.groups())
        log = text[start:m.start()]
        start = m.end()
        if loose:
            raise ValueError(f'Unrecovered ball in {m[0]}')
        if case == 0:
            passed = call == 5 and y > 93
        elif case == 1:
            passed = user == runner == winner == 1 and y > 46
        elif case == 2:
            passed = winner == runner == 8 and user < 7 and y < 42
        elif case == 3:
            passed = friendly > 0
        elif case in (4, 5):
            carrier = 3 if case == 4 else 0
            passed = runner == carrier and bool(re.search(
                rf'Return block escort=1 pursuer=[89] carrier={carrier} ', log))
        elif case == 6:
            passed = pile > 0 and call == 1
        else:
            pickup = re.search(r'Live fumble recovery slot=\d+ turn=\d time=([.\d]+)', log)
            passed = pickup and float(pickup[1]) >= 1.5 and winner == runner
        if not passed:
            raise ValueError(m[0])
    print('Passed touchdown follow-through, both pickup directions, teammate contact, '
          'RB and QB escorts, pile contact and delayed pickup.')


if __name__ == '__main__':
    check(Path(sys.argv[1]).read_text(errors='replace'))
