#!/usr/bin/env bash
# Offline only. Uses the local Kimodo checkout and virtual environment.
set -euo pipefail
cd "$(dirname "$0")/../../.."
cache=${XDG_CACHE_HOME:-$HOME/.cache}/rushyard-athlete
tools=tools/motion/posebench
output=${1:-$cache/posebench}
export CHECKPOINT_DIR=${CHECKPOINT_DIR:-$cache/tackle}
export PYTHONPATH="$CHECKPOINT_DIR/kimlibs:$CHECKPOINT_DIR/kimodo:$CHECKPOINT_DIR/kimodo/MotionCorrection/python:${PYTHONPATH:-}"
export OMP_NUM_THREADS=4
py=${KIMODO_PYTHON:-$cache/training/venv/bin/python}
mkdir -p "$output"
args=(-PoseBench -UseFixedTimeStep -FPS=60 -nullrhi -unattended -nosound -stdout -FullStdOutLogOutput)
for tag in C L; do
    if [[ $tag == C ]]; then export RUSH_CONTACT=off; else export RUSH_CONTACT=auto; fi
    "./Play Throwing Practice.sh" -YardThrowsCheck "${args[@]}" > "$output/$tag-0.log" 2>&1
    "./Play One on One.sh" -YardOneCheck -DuelTest=35 "${args[@]}" > "$output/$tag-1.log" 2>&1
    grep 'Throwing FINAL completions=3 attempts=3' "$output/$tag-0.log"
done
grep 'Secure SOMA tick=30.*ground=1' "$output/L-0.log"
grep 'OneHit tick=1 ' "$output/L-1.log"
for tag in A L;do "$py" "$tools/generate.py" "$output" "$tag";done
node "$tools/mesh.mjs" "$output/mesh.js"
node_modules/.bin/esbuild "$tools/view.js" --bundle --minify --outfile="$output/view.js"
"$py" "$tools/package.py" "$output"
