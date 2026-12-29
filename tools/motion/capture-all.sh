#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
dir=Unreal/Rushyard/Saved/Screenshots/LinuxEditor
out=docs/screenshots/Pro
log="${1:-Unreal/Rushyard/Saved/LabAll.log}"
mkdir -p "$out"
if [[ ${2:-} != --encode && ${2:-} != --pickup ]]; then
    bash tools/ue-build.sh
    setsid --wait "${UE_ROOT:-$HOME/UnrealEngine-5.9}/Engine/Binaries/Linux/UnrealEditor" "$PWD/Unreal/Rushyard/Rushyard.uproject" -game -windowed -ResX=1280 -ResY=720 -NoSplash -YardLabAll -unattended -nosound -RenderOffscreen -stdout -FullStdOutLogOutput > "$log" 2>&1
fi
base="$log"
if [[ ${2:-} == --pickup ]]; then base="${3:?Provide the full capture log}"; fi
python3 - "$dir" "$log" "$base" <<'PY'
from pathlib import Path
import sys,re
root,log,base=map(Path,sys.argv[1:])
def traced(file):
    return [int(s) for s in re.findall(r'Tracing Screenshot "Lab(\d+)"',file.read_text(errors='replace'))]
images=traced(base)
if base!=log and traced(log)!=list(range(360,432))+list(range(720,1296)):
    raise SystemExit("Incomplete contact re-render")
if images!=list(range(1296)) or any(not (root/f"Lab{i:03}.png").is_file() for i in images):
    raise SystemExit("Incomplete Unreal render")
PY
python3 tools/motion/verify_all.py "$log"
python3 tools/motion/pads_check.py "$log"
python3 tools/motion/sole_check.py "$log" --all
python3 tools/motion/air_check.py "$log"
python3 tools/motion/air_holdout.py "$log"
for film in MotionLab FieldTests; do
    first=0; frames=432
    if [[ "$film" == FieldTests ]]; then first=432; frames=864; fi
    ffmpeg -y -v error -framerate 30 -start_number "$first" -i "$dir/Lab%03d.png" -frames:v "$frames" -an -c:v libx264 -crf 16 -preset veryfast -pix_fmt yuv420p -movflags +faststart "$out/$film.tmp.mp4"
    test "$(ffprobe -v error -select_streams v -show_entries stream=nb_frames -of csv=p=0 "$out/$film.tmp.mp4")" = "$frames"
    mv "$out/$film.tmp.mp4" "$out/$film.mp4"
done
python3 tools/motion/review.py
python3 tools/motion/field_tests.py "$log"
