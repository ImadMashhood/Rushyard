"""Generate the uniform in 3D from the studio T-pose using local Hunyuan 2.1 weights."""
from pathlib import Path
from PIL import Image
import torch
from hy3dshape.pipelines import Hunyuan3DDiTFlowMatchingPipeline
out=Path(__file__).resolve().parents[2]/'art/Field'
src=next(Path.home().glob('.cache/roaddash-models/hf/models--tencent--Hunyuan3D-2.1/snapshots/*/hunyuan3d-dit-v2-1'))
pipe=Hunyuan3DDiTFlowMatchingPipeline.from_single_file(str(src/'model.fp16.ckpt'),str(src/'config.yaml'),device='cpu')
pipe.device=torch.device("cuda")
pipe.conditioner.cuda()
def switch(a,b):
    def before(module,inputs):
        if next(module.parameters()).device.type=="cpu":
            a.cpu(); torch.cuda.empty_cache(); b.cuda()
    b.register_forward_pre_hook(before)
switch(pipe.conditioner,pipe.model)
switch(pipe.model,pipe.vae)
with torch.inference_mode():
    mesh=pipe(image=Image.open(out/'Tpose.png').convert('RGBA'),generator=torch.Generator('cuda').manual_seed(23),num_inference_steps=36,octree_resolution=384,num_chunks=6000)[0]
    mesh.export(out/'Source.ply')
    print(mesh,mesh.bounds)
