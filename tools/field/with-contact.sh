#!/usr/bin/env bash
# A private socket per local match. No CUDA/Python imports in the game.
set -eu
mode=${RUSH_CONTACT:-auto}
trial=0
for arg in "$@"; do
    case "$arg" in
        -CpuFirst|-CpuBaseline) trial=1; mode=cpu ;;
    esac
done
root="${XDG_CACHE_HOME:-$HOME/.cache}/rushyard-athlete/contact"
if [[ $mode == off || ! -x "${FIELD_CACHE:-$HOME/.cache/rushyard-athlete/field}/venv/bin/python" || ! -r art/Field/Controller/unified_pipeline.onnx ]];then
    if ((trial));then
        echo "CPU trial requires the field venv and art/Field/Controller/unified_pipeline.onnx" >&2
        exit 1
    fi
    echo "Using Rushyard's built-in impact response" >&2
    exec "$@"
fi
mkdir -p "$root"
private=$(mktemp -d /tmp/ry-pair.XXXXXXXX)
log="$root/worker-$$.log"
if ((trial));then log="${RUSH_TRIAL_LOG:-$log}";fi
address="$private/soma"
(
    source tools/field/env.sh
    args=()
    if [[ " $* " == *" -YardThrows "* ]]; then args+=(--possession); fi
    if ((trial));then
        args=(--possession --verify)
    fi
    if [[ $mode == cpu ]];then args+=(--cpu);fi
    exec "$py" -u tools/field/contact.py "$address" "${args[@]}"
) >"$log" 2>&1 &
worker=$!
cleanup(){
    kill "$worker" 2>/dev/null || true
    wait "$worker" 2>/dev/null || true
    if [[ -S $address ]];then unlink "$address";fi
    rmdir "$private"
}
trap cleanup EXIT
for ((i=0;i<(trial?1800:200);i++));do
    if [[ -S $address ]] || ! kill -0 "$worker" 2>/dev/null; then break; fi
    sleep .05
done
if [[ -S $address ]];then
    echo "SOMA worker ready. Log $log" >&2
    "$@" "-YardPair=$address"
else
    if ((trial));then
        echo "SOMA CPU trial failed to start. See $log" >&2
        exit 1
    fi
    echo "SOMA unavailable, using local impact response. See $log" >&2
    "$@"
fi
