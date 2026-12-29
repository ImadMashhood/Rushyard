#!/usr/bin/env bash
# Offline-only, pinned teacher. No training dependencies are used by Rushyard.
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
cache="${ATHLETE_CACHE:-$HOME/.cache/rushyard-athlete}"
mkdir -p "$cache"
cd "$cache"
rev=ad3be4df7d0841c30d2cb1e26d2a60262ce43b6d
if [[ ! -e proto ]]; then
    git init -q proto
    git -C proto fetch --depth=1 https://github.com/NVlabs/ProtoMotions.git "$rev"
    GIT_LFS_SKIP_SMUDGE=1 git -C proto checkout --detach FETCH_HEAD
fi
test "$(git -C proto rev-parse HEAD)" = "$rev"
cd proto
checkpoint=data/pretrained_models/motion_tracker/anatomic_soma_bones_fsq/inference_last.ckpt
motion=data/motion_for_trackers/anatomic_soma_bones_seed_mini.pt
for f in "$checkpoint" "$motion"; do
    digest=$(git show "HEAD:$f" | awk -F: '/^oid sha256:/{print $2}')
    if ! echo "$digest  $f"|sha256sum -c --status; then
        curl -fLSs --retry 2 "https://media.githubusercontent.com/media/NVlabs/ProtoMotions/$rev/$f" -o "$f.download"
        echo "$digest  $f.download"|sha256sum -c -
        mv "$f.download" "$f"
    fi
done
if [[ ! -f ../venv/bin/uv ]]; then
    "${PYTHON:-python3.12}" -m venv ../venv
    ../venv/bin/python -m pip install uv
fi
py=$cache/venv/bin/python
../venv/bin/uv pip install --python "$py" --index https://download.pytorch.org/whl/cpu torch==2.8.0+cpu
../venv/bin/uv pip install --python "$py" -e . -r requirements_mujoco.txt 'numpy<2.4' onnx
export PYTHONPATH="$PWD" OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 WANDB_MODE=disabled MUJOCO_GL=egl
opts=(--headless --simulator mujoco --num-envs 1 --checkpoint "$checkpoint" --motion-file "$motion")
"$py" protomotions/inference_agent.py --full-eval "${opts[@]}" >../eval.log 2>&1
grep 'eval/success_rate:' ../eval.log
export TRIALS="$cache/measure" WORKERS="${WORKERS:-3}"
[[ "$WORKERS" =~ ^[1-9][0-9]*$ ]]
pids=()
for (( i=0;i<WORKERS;i++ ));do
    WORKER=$i "$py" -u "$root/tools/athlete/collect.py" "${opts[@]}" >"../push$i.log" 2>&1 &
    pids+=("$!")
done
for pid in "${pids[@]}";do wait "$pid";done
"$py" "$root/tools/athlete/train.py" "$TRIALS"
