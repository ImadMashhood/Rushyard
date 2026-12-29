export FIELD_CACHE="${FIELD_CACHE:-$HOME/.cache/rushyard-athlete/field}"
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
nv="$HOME/.cache/roaddash-models/pixal-venv/lib/python3.12/site-packages/nvidia"
if [[ -d "$FIELD_CACHE/venv/lib/python3.12/site-packages/nvidia/cudnn" ]]; then nv="$FIELD_CACHE/venv/lib/python3.12/site-packages/nvidia"; fi
for lib in "$nv"/*/lib;do [[ -d "$lib" ]] || continue; export LD_LIBRARY_PATH="$lib:${LD_LIBRARY_PATH:-}";done
py="$FIELD_CACHE/venv/bin/python"
