#!/usr/bin/env bash
# Build optional caches once, outside gameplay. Keep the release environment small.
set -euo pipefail
cd "$(dirname "$0")/../.."
source tools/field/env.sh
"$py" tools/field/fast_scan.py
"$py" tools/field/recover_step.py
if [[ "${RUSH_CONTACT:-auto}" != cpu ]]; then
    exporter="${RUSH_EXPORT_PYTHON:-$HOME/.cache/rushyard-athlete/training/venv/bin/python}"
    if [[ ! -x "$exporter" ]]; then
        echo "Native scan built. Set RUSH_EXPORT_PYTHON to a Python environment with onnx, onnxruntime, mujoco, scipy and numpy to prepare CUDA graphs." >&2
        exit 1
    fi
    "$exporter" tools/field/prepare-graphs.py
fi
