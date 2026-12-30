#!/usr/bin/env bash
# One set of rules, two field layouts. Keep the same input backend and
# contact worker as the 7v7 game, including on a direct defensive start.
set -euo pipefail
cd "$(dirname "$(realpath "$0")")"
if [[ -n ${DISPLAY:-} && -z ${SDL_VIDEO_DRIVER:-} && -z ${SDL_VIDEODRIVER:-} ]];then
    export SDL_VIDEO_DRIVER=x11,wayland
fi
game=Builds/OneHit/Linux/Rushyard.sh
if [[ ${RUSH_MOTION_TRIAL:-0} == 1 ]]; then
    game=Builds/Motion/Linux/Rushyard.sh
    if [[ ! -x $game ]]; then
        echo "Build the trial with RUSH_MOTION_TRIAL=1 tools/package-linux.sh first." >&2
        exit 1
    fi
fi
if [[ ! -x $game ]]; then
    echo "Build Rushyard with tools/package-linux.sh first." >&2
    exit 1
fi
exec tools/field/with-contact.sh "$game" -YardThrows -windowed -ResX=1600 -ResY=900 -sm5 -noraytracing -NoSplash \
    '-ini:Engine:[SystemSettings]:r.PSOPrecaching=0,[SystemSettings]:r.PSOPrecache.ProxyCreationStrategy=0,[SystemSettings]:t.MaxFPS=60' "$@"
