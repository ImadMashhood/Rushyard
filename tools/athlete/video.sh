#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
src=Unreal/Rushyard/Saved/Screenshots/LinuxEditor
out=docs/screenshots/Pro/ContactLab.mp4
if [[ -z ${1:-} ]]; then
    bash tools/ue-build.sh
    log=Unreal/Rushyard/Saved/ContactFilm.log
    setsid --wait "${UE_ROOT:-$HOME/UnrealEngine-5.9}/Engine/Binaries/Linux/UnrealEditor" "$PWD/Unreal/Rushyard/Rushyard.uproject" -game -windowed -ResX=1280 -ResY=720 -NoSplash -unattended -nosound -RenderOffscreen -YardBalanceFilm -stdout -FullStdOutLogOutput >"$log" 2>&1
else log="$1"; fi
python3 - "$log" <<'PY'
from pathlib import Path
import re,sys
log=Path(sys.argv[1]).read_text(errors='replace')
assert list(map(int,re.findall(r'Tracing Screenshot "Force(\d+)"',log)))==list(range(600))
rows=[r.split(',') for r in re.findall('ResponseFilm,([^\\n]+)',log)]
for i in range(5):
    take=[r for r in rows if int(r[0])//120==i]
    assert len(take)>40 and max(int(x[2]) for x in take)==18
    assert (take[-1][-1].strip()=='2')==(i!=3)
PY
ffmpeg -y -v error -framerate 30 -start_number 0 -i "$src/Force%03d.png" -frames:v 600 -an -c:v libx264 -crf 16 -preset veryfast -pix_fmt yuv420p -movflags +faststart "$out.tmp.mp4"
test "$(ffprobe -v error -select_streams v -show_entries stream=nb_frames -of csv=p=0 "$out.tmp.mp4")" = 600
mv "$out.tmp.mp4" "$out"
