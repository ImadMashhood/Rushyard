"""Optional read-only scan of the MuJoCo contact array at each substep."""

import ctypes as ct
import hashlib
import os
from pathlib import Path
import subprocess
import tempfile

import mujoco as mj
import numpy as np

from field import OUTPUT

SOURCE = Path(__file__).with_name("scan.cpp")
INCLUDE = Path(mj.__file__).parent / "include"
KEY = hashlib.sha256(SOURCE.read_bytes() + mj.__version__.encode()).hexdigest()
LIB = (SOURCE.with_suffix(".dll") if os.name == "nt" else OUTPUT / "native" / (KEY + ".so"))


def build():
    if os.name == 'nt':
        with tempfile.TemporaryDirectory() as tmp:
            subprocess.run(['cl.exe', '/nologo', '/O2', '/LD', '/MT', '/EHsc',
                            '/std:c++17', '/I'+str(INCLUDE), str(SOURCE),
                            '/link', '/EXPORT:scan_pairs', '/OUT:'+str(LIB),
                            '/IMPLIB:'+str(Path(tmp)/'scan.lib')], cwd=tmp, check=True)
        return
    LIB.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=LIB.parent) as tmp:
        out = Path(tmp) / "scan.so"
        subprocess.run(
            [
                "c++",
                "-O3",
                "-shared",
                "-fPIC",
                "-std=c++17",
                "-I",
                INCLUDE,
                SOURCE,
                "-o",
                out,
            ],
            check=True,
        )
        os.replace(out, LIB)


def load():
    if os.getenv("RUSH_NATIVE") == "0" or not LIB.is_file():
        return None
    try:
        scan = ct.CDLL(str(LIB)).scan_pairs
        scan.argtypes = [
            ct.c_void_p,
            ct.c_void_p,
            ct.c_void_p,
            ct.c_int,
            ct.c_void_p,
            ct.POINTER(ct.c_int),
        ]
        scan.restype = ct.c_int
        return scan
    except (OSError, AttributeError):
        return None


class Scanner:
    def __init__(self, ground):
        self.ground = np.array([i in ground for i in range(54)], np.uint8)
        self.rows = np.empty(1024, np.int32)
        self.mask = ct.c_int()
        self.lookup = self.ground.ctypes.data
        self.buffer = self.rows.ctypes.data

    def read(self, m, d):
        n = scan_pairs(
            m._address,
            d._address,
            self.buffer,
            len(self.rows),
            self.lookup,
            ct.byref(self.mask),
        )
        if n < 0:
            return None  # Use the unbounded NumPy path for very dense piles.
        return self.rows[:n], self.mask.value


if __name__ == "__main__":
    build()
    print(LIB)
scan_pairs = load()
