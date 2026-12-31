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
LIB = SOURCE.with_suffix('.dll') if os.name == 'nt' else OUTPUT / 'native' / (KEY+'.so')


class Job(ct.Structure):
    _fields_ = [('model', ct.c_void_p), ('data', ct.c_void_p), ('target', ct.c_void_p),
                ('height', ct.c_double), ('stand', ct.c_double), ('power', ct.c_double),
                ('steps', ct.c_int), ('grounded', ct.c_int),
                ('rotations', ct.c_void_p), ('joints', ct.c_void_p),
                ('cosine', ct.c_void_p), ('sine', ct.c_void_p),
                ('goal', ct.c_void_p), ('blend', ct.c_double)]


def build():
    root = Path(mj.__file__).parent
    if os.name == 'nt':
        # Build against the exact DLL shipped by the pinned wheel. Wheels
        # can omit the SDK import library, so generate it from our imports.
        dll, = root.glob('mujoco*.dll')
        with tempfile.TemporaryDirectory() as tmp:
            definition = Path(tmp)/'mujoco.def'
            definition.write_text('LIBRARY '+dll.name+'\nEXPORTS\nmj_step\nmj_forward\n'
                                  'mj_differentiatePos\nmj_integratePos\nmj_fwdPosition\nmj_kinematics\n'
                                  'mju_negQuat\nmju_mulQuat\nmju_quat2Vel\n')
            subprocess.run(['lib.exe','/nologo','/machine:x64','/def:'+str(definition),
                            '/out:mujoco.lib'], cwd=tmp, check=True)
            subprocess.run(['cl.exe','/nologo','/O2','/LD','/MT','/EHsc','/std:c++17',
                            '/I'+str(root/'include'),str(SOURCE),'mujoco.lib','/link',
                            '/EXPORT:recover_step','/EXPORT:recovery_abi','/OUT:'+str(LIB)],
                           cwd=tmp,check=True)
        return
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
        library = ct.CDLL(str(LIB))
        if library.recovery_abi() != ct.sizeof(Job):
            return None
        step = library.recover_step
        step.argtypes = [ct.POINTER(Job),ct.c_int,ct.c_int]
        step.restype = None
        return step
    except (OSError, AttributeError):
        return None


if __name__ == '__main__':
    build()
    if load() is None:
        raise RuntimeError("Native recovery load failed")
    print(LIB)
