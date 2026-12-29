#!/usr/bin/env bash
# A/B launch only. Regular Play Full Game does not need the sprint worker.
set -euo pipefail
cd "$(dirname "$(realpath "$0")")"
source tools/field/env.sh
round=${RUSH_RUN_ROUND:-331}
case "$round" in
    331) source_pt=Training/runs/gen5-5/foundation.pt; name=run-331 ;;
    100) source_pt=Training/runs/gen5-02/pace-4-5.60-balance.pt; name=run-560 ;;
    *) echo "Choose RUSH_RUN_ROUND=331 or 100" >&2; exit 2 ;;
esac
cache="$HOME/.cache/rushyard-athlete/$name"
model="$cache/steering.onnx"
if [[ ! -s "$model" || "$source_pt" -nt "$model" ]]; then
    "$HOME/.cache/rushyard-athlete/training/venv/bin/python" Training/export_run_trial.py "$cache" "$round"
fi
dir=$(mktemp -d /tmp/ry-run.XXXXXXXX)
log="$cache/worker-$$.log"
"$py" -u tools/field/run_trial.py "$model" "$dir/run" --round "$round" >"$log" 2>&1 &
pid=$!
cleanup(){
    kill "$pid" 2>/dev/null || true
    wait "$pid" 2>/dev/null || true
    rm -f "$dir/run"
    rmdir "$dir"
}
trap cleanup EXIT
for ((i=0;i<300;i++));do
    if [[ -S $dir/run ]] || ! kill -0 "$pid" 2>/dev/null; then break; fi
    sleep .05
done
if [[ ! -S $dir/run ]];then cat "$log" >&2;exit 1;fi
echo "Gen 5 live sprint trial, round $round. Log $log"
"./Play Full Game.sh" "-ProtoRun=$dir/run" "-ProtoRound=$round" "$@"
