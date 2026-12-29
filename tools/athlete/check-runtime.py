"""Audit ELF imports across the Linux package, including dynamically loaded plugins."""
from pathlib import Path
import re, subprocess, sys
root=Path(sys.argv[1] if len(sys.argv)>1 else 'Builds/OneHit/Linux')
game=root/'Rushyard/Binaries/Linux/Rushyard'
assert game.is_file(), 'Package missing'
denied=re.compile(r'lib(cuda|cudnn|cublas|cufft|curand|cusolver|cusparse|nvidia|nvrtc|nvoptix|nvinfer|nvonnx|torch|python|mujoco|nccl|nvToolsExt|nvJitLink)',re.I)
count=0
bad=[]
for f in root.rglob('*'):
    if not f.is_file() or (f!=game and '.so' not in f.name):continue
    with f.open('rb') as stream:
        if stream.read(4)!=b'\x7fELF':continue
    count+=1
    dyn=subprocess.check_output(['readelf','-d',str(f)],text=True)
    for name in re.findall(r'\(NEEDED\).*?\[(.*?)\]',dyn):
        if denied.search(name):bad.append((str(f),name))
assert not bad,bad
print(f'{count} Linux binaries checked. No direct NVIDIA, CUDA, PyTorch, Python or MuJoCo imports.')
