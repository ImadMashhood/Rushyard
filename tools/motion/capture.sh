#!/usr/bin/env bash
set -eu -o pipefail
cd "$(dirname "$0")/../.."
dir=Unreal/Rushyard/Saved/Screenshots/LinuxEditor
output=docs/screenshots/Pro/MotionLab.mp4
mkdir -p "$(dirname "$output")"
stamp=$(mktemp)
trap 'rm -f -- "$stamp" "$stamp.log"' EXIT
if [[ ${1:-} != --encode ]]; then
    bash tools/ue-build.sh
    setsid --wait "${UE_ROOT:-$HOME/UnrealEngine-5.9}/Engine/Binaries/Linux/UnrealEditor" "$PWD/Unreal/Rushyard/Rushyard.uproject" -game -windowed -ResX=1600 -ResY=900 -NoSplash -YardLabFilm -unattended -nosound -RenderOffscreen -stdout -FullStdOutLogOutput | tee "$stamp.log"
    python3 tools/motion/sole_check.py "$stamp.log"
    for i in $(seq -w 0 431);do
        test "$dir/Lab$i.png" -nt "$stamp" || { echo "Missing frame $i"; exit 1; }
    done
fi
ffmpeg -y -v error -framerate 30 -i "$dir/Lab%03d.png" -frames:v 432 -an -c:v libx264 -crf 16 -preset fast -pix_fmt yuv420p -movflags +faststart "$output"
test "$(ffprobe -v error -select_streams v -show_entries stream=nb_frames -of csv=p=0 "$output")" = 432
python3 tools/motion/review.py
