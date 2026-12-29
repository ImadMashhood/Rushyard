"""Optional parallel integration of independent single-body MuJoCo worlds."""
import ctypes as ct
import hashlib
import os
from pathlib import Path
import subprocess
import tempfile
import mujoco as mj
from field import OUTPUT

SOURCE = Path(__file__).with_suffix('.cpp')
KEY = hashlib.sha256(SOURCE.read_bytes()+mj.__version__.encode()).hexdigest()
LIB = OUTPUT / 'native' / (KEY+'.so')


class Job(ct.Structure):
    _fields_ = [('model', ct.c_void_p), ('data', ct.c_void_p), ('target', ct.c_void_p),
                ('height', ct.c_double), ('stand', ct.c_double), ('power', ct.c_double),
                ('steps', ct.c_int)]


def build():
    root = Path(mj.__file__).parent
    lib = next(root.glob('libmujoco.so.*'))
    LIB.parent.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(dir=LIB.parent) as tmp:
        out = Path(tmp)/'step.so'
        subprocess.run(['c++','-O3','-fPIC','-shared','-std=c++17','-fopenmp',
                        '-I',root/'include', SOURCE,lib,'-Wl,-rpath,'+str(root),'-o',out],check=True)
        os.replace(out,LIB)


def load():
    if os.getenv('RUSH_NATIVE') == '0' or not LIB.is_file():
        return None
    try:
        step = ct.CDLL(str(LIB)).recover_step
        step.argtypes = [ct.POINTER(Job),ct.c_int,ct.c_int]
        step.restype = None
        return step
    except (OSError, AttributeError):
        return None


if __name__ == '__main__':
    build()
    print(LIB)
