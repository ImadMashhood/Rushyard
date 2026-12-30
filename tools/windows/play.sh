#!/bin/bash
set -eu
cd "$(dirname "$0")"
if [[ -z ${DISPLAY:-} ]]; then
    echo "WSLg is unavailable. Update WSL, restart Windows and try again."
    exit 1
fi
export SDL_VIDEO_DRIVER=x11 SDL_AUDIO_DRIVER=pulseaudio
export LD_LIBRARY_PATH="/usr/lib/wsl/lib:${LD_LIBRARY_PATH:-}"
gpu=/usr/share/vulkan/icd.d/dzn_icd.x86_64.json
software=/usr/share/vulkan/icd.d/lvp_icd.x86_64.json
args=(-YardThrows -windowed -sm5 -noraytracing -NoSplash "-UserDir=$HOME/Saves")
if [[ ${1:-} != --software && -e /dev/dxg && -r $gpu ]] &&
    VK_DRIVER_FILES="$gpu" vulkaninfo --summary >"$HOME/graphics.log" 2>&1 &&
    grep -q deviceName "$HOME/graphics.log"; then
    export VK_DRIVER_FILES="$gpu"
    args+=(-ResX=1280 -ResY=720)
else
    echo "Using slow CPU graphics. For acceleration, update your Windows GPU driver and WSL."
    export VK_DRIVER_FILES="$software"
    args+=(-AllowSoftwareRendering -ResX=800 -ResY=450)
fi
exec ./Rushyard/Binaries/Linux/Rushyard Rushyard "${args[@]}" \
    '-ini:Engine:[SystemSettings]:r.PSOPrecaching=0,[SystemSettings]:r.PSOPrecache.ProxyCreationStrategy=0,[SystemSettings]:t.MaxFPS=60,[SystemSettings]:r.ShadowQuality=0,[SystemSettings]:r.ScreenPercentage=75'
