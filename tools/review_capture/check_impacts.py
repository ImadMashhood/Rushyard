"""Check a -YardThrowsCheck -Covered -SignatureReel log for physics handoffs."""
import re
import sys
from pathlib import Path


def check(log):
    if 'Signature suite complete' not in log or 'invalid solver' in log:
        raise ValueError('Incomplete reel or failed solver')
    takes = re.split(r'Signature test case=(\d+)', log)
    cases = dict(zip(map(int, takes[1::2]), takes[2::2]))
    if set(cases) != set(range(10)):
        raise ValueError('Run the full ten-outcome fixture')
    for i, data in cases.items():
        if f'Signature end id={i} ' not in data:
            raise ValueError(f'Missing end of take {i}')
        if i == 1:
            if "Step through exit carrier=1 injured=8" not in data or "end id=1 owner=1 down=0 flags=2" not in data:
                raise ValueError("Carrier did not retain the live ball after the counter")
            hits = re.findall(r"Step through beat=(\d+) boot to helmet=([\d.]+) hip=([\d.]+) target=([\d.]+)", data)
            if [r[0] for r in hits] != ["36", "53"] or any(float(r[1]) > 23 for r in hits) or float(hits[1][3]) > 32:
                raise ValueError(f"Missed follow-through: {hits}")
            trail = re.findall(r"Step through beat=\d+ .*trail=([\d.]+)",data)
            if len(trail)!=2 or min(map(float,trail))<=60:
                raise ValueError(f"Trailing foot too close to the mask: {trail}")
            fall = re.findall(r"Step ragdoll beat=(\d+) age=(\d+) weight=([\d.]+) hip=([\d.]+) ground=(\d+)", data)
            if [(int(b), int(a), float(w)) for b, a, w, _, _ in fall] != [
                    (38, 0, 0.), (39, 1, 1.), (48, 10, 1.), (53, 15, 1.), (69, 31, 1.)]:
                raise ValueError(f"Early release missing or interrupted: {fall}")
            press = re.search(r"Step ragdoll beat=48 .*helmet=([0-9.]+)", data)
            if not press or not 8 < float(press[1]) < 41:
                raise ValueError("Missing helmet drive during the physics handoff")
            start, first = (float(row[3]) for row in fall[:2])
            if not (87 < start < 97 and 0 < start-first < 13 and int(fall[3][4]) > 0):
                raise ValueError(f"Discontinuous release or missed turf: {fall}")
            if not re.search(r"Independent SOMA actor=8 age=30 .*rise=0 done=0 calls=0 ", data):
                raise ValueError("Expected a passive fall until recovery")
            if not re.search(r"Independent SOMA actor=8 .*done=1", data):
                raise ValueError("Missing isolated recovery after carrier kick")
            continue
        if i in (2, 3, 7):
            # The Moss winner and vault escape retain a live possession.
            owner = 8 if i == 3 else 1
            if f'end id={i} owner={owner} ' not in data:
                raise ValueError(f'Incorrect possession after take {i}')
            continue
        lines = [s for s in data.splitlines()
                 if any(k in s for k in ('Signature release', 'SlamContact', 'KickContact'))]
        if len(lines) != 1 or 'tick=1 blend=1.00/1.00' not in lines[0]:
            raise ValueError(f'Take {i} did not enter both bodies on impact: {lines}')
        if i == 4 and ('helper=9' not in lines[0] or 'Triple solver tick=61' not in data):
            raise ValueError('Missing the low defender during the fall')
        if i < 8:
            high, low = map(float, re.search(r'distances=([\d.]+)/([\d.]+)', lines[0]).groups())
            if high > (8 if i == 1 else 22) or low > (19 if i == 4 else 15):
                raise ValueError(f'Unreached contact in take {i}: {high}, {low}')
        if i == 9:
            error = [float(x) for x in re.findall(r'Mask fit beat=\d+ foot=\d error=([\d.]+)',data)]
            if len(error)<2 or max(error[-2:])>3:
                raise ValueError(f'Take {i} missed the paired boot targets: {error[-2:]}')
        if f'end id={i} owner=1 down=1' not in data:
            raise ValueError(f'Missing down in take {i}')
    print('All ten outcomes passed. Six immediate solver entries, three live possession releases and one step-through.')


if __name__ == '__main__':
    check(Path(sys.argv[1]).read_text(errors='replace'))
