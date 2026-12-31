"""Entry point for the isolated Python runtime packaged with Rushyard."""
import ctypes
from ctypes import wintypes
from pathlib import Path
import os
import sys
import threading
import traceback


def watch_game(pid):
    kernel = ctypes.WinDLL('kernel32', use_last_error=True)
    kernel.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
    kernel.OpenProcess.restype = wintypes.HANDLE
    kernel.WaitForSingleObject.argtypes = [wintypes.HANDLE, wintypes.DWORD]
    kernel.WaitForSingleObject.restype = wintypes.DWORD
    handle = kernel.OpenProcess(0x00100000, False, pid)
    if not handle:
        raise ctypes.WinError(ctypes.get_last_error())
    def wait():
        kernel.WaitForSingleObject(handle, 0xffffffff)
        os._exit(0)
    threading.Thread(target=wait, daemon=True).start()


def main():
    log, pipe, pid = sys.argv[1:4]

    sys.stdout = sys.stderr = open(log, 'w', encoding='utf-8', buffering=1)
    try:
        watch_game(int(pid))
        base = Path(__file__).resolve().parent
        os.environ['FIELD_MODEL'] = str(base.parents[1] / 'art' / 'Field' / 'Controller')
        os.environ['FIELD_CACHE'] = str(Path(log).parent / 'SOMA')
        os.environ['OMP_NUM_THREADS'] = os.environ['OPENBLAS_NUM_THREADS'] = '1'
        sys.path.insert(0, str(base))
        from contact import serve
        cuda = '--cuda' in sys.argv[4:]
        if '--study' in sys.argv[4:]:
            os.environ['RUSH_WORKER_TIMING'] = '1'
        serve(pipe, cuda=cuda, possession=True, require_cuda=cuda, verify=True)
    except Exception:
        traceback.print_exc()
        sys.exit(1)


if __name__ == '__main__':
    main()
