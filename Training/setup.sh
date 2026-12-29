#!/usr/bin/env bash
# Rebuild on Linux with Python 3.12, uv and an NVIDIA driver.
set -euo pipefail
home="$HOME/.cache/rushyard-athlete"
repo="${PROTO_ROOT:-$home/proto}"
commit=ad3be4df7d0841c30d2cb1e26d2a60262ce43b6d
prior=data/pretrained_models/gpc_prior/anatomic_soma_bones/inference_last.ckpt
sha=c99ea64c95d517a8e55e14526163f5523c2ef1d3412e45bbf0129778167759ba
mkdir -p "$home/training"
if [[ ! -d "$repo" ]];then
 git init "$repo"
 git -C "$repo" remote add origin https://github.com/NVlabs/ProtoMotions.git
 git -C "$repo" fetch --filter=blob:none --depth=1 origin "$commit"
 GIT_LFS_SKIP_SMUDGE=1 git -C "$repo" checkout --detach FETCH_HEAD
fi
[[ "$(git -C "$repo" rev-parse HEAD)" == "$commit" ]] || { echo "Set PROTO_ROOT to a new directory for the pinned checkout";exit 1; }
if ! echo "$sha  $repo/$prior" |sha256sum -c --status;then
 curl -fsSL --retry 2 "https://media.githubusercontent.com/media/NVlabs/ProtoMotions/$commit/$prior" -o "$repo/$prior.partial"
 echo "$sha  $repo/$prior.partial"|sha256sum -c
 mv "$repo/$prior.partial" "$repo/$prior"
fi
envdir="$home/training/venv"
if [[ ! -e "$envdir/bin/python" ]];then
 uvbin=$(command -v uv || echo "$HOME/.cache/roaddash-models/bootstrap/bin/uv")
 "$uvbin" venv --python 3.12 "$envdir"
 "$uvbin" pip install --python "$envdir/bin/python" torch==2.8.0 --index-url https://download.pytorch.org/whl/cu128
 "$uvbin" pip install --python "$envdir/bin/python" -r "$repo/requirements_mujoco.txt" 'numpy==2.3.5' 'mujoco==4.2.0' 'lightning==2.5.6' 'onnx>=1.17'
fi
uvbin=$(command -v uv || echo "$HOME/.cache/roaddash-models/bootstrap/bin/uv")
"$uvbin" pip install --python "$envdir/bin/python" "mujoco==4.2.0" "mujoco-warp==4.2.0" "warp-lang==1.20.1" scipy
PYTHONPATH="$repo" "$envdir/bin/python" -c 'from protomotions.agents.peft.prior_with_peft import DiscretePriorWithPEFT;import torch,mujoco;assert torch.cuda.is_available();print(torch.cuda.get_device_name(),mujoco.__version__)'
