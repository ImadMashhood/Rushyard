"""From the repo root, run python3 tools/field/test_long_session.py."""
import socket
import subprocess
import sys


def connect(path):
    link = socket.socket(socket.AF_UNIX, socket.SOCK_SEQPACKET)
    link.settimeout(2.)
    link.connect(path)
    return link


def check(path):
    import numpy as np
    from contact import HEADER, WIDTH
    from test_coverage_pressure import poses

    cmd = np.zeros(HEADER + 4 * WIDTH, dtype='<f4')
    cmd[3], cmd[8], cmd[9], cmd[12] = 1, 1/60, 1, 256
    cmd[HEADER:] = poses(.45, .30).ravel()

    def play(link, ticks):
        for frame in range(ticks):
            cmd[:2] = (3, 0) if not frame else (4, frame + 1)
            link.sendall(cmd.tobytes())
            result = np.frombuffer(link.recv(4096), dtype='<f4')
            assert result.size == 185 and result[0] == frame + 1 and np.isfinite(result).all(), frame
        print('SOMA completed', ticks, 'ticks')

    with connect(path) as s:
        play(s, 900)
        play(s, 4)
        # An out-of-range absolute request must still close this session.
        s.sendall(np.array([1., 781.], dtype='<f4').tobytes())
        assert not s.recv(4096)
    with connect(path) as s:
        play(s, 5)


if __name__ == '__main__':
    if len(sys.argv) == 1:
        subprocess.run(['bash', '-c',
                        'source tools/field/env.sh && exec tools/field/with-contact.sh "$py" "$0" --worker',
                        __file__], check=True)
    elif sys.argv[-1].startswith('-YardPair='):
        check(sys.argv[-1].split('=', 1)[1])
    else:
        raise SystemExit("The local contact worker is unavailable")
