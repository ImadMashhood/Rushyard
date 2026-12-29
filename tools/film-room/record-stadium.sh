#!/usr/bin/env bash
# Render the actual field and athlete at a fixed simulation tick. No sound.
set -euo pipefail
cd "$(dirname "$0")/../.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/rushyard-stadium-XXXXXXXX")
echo "Saving game screenshots under $dir"
timeout 600 ./Play\ Rushyard.sh -UseFixedTimeStep -FPS=60 -RenderOffscreen -NoVSync -unattended \
    -nosound -NoCrashDialog -stdout -FullStdOutLogOutput -UserDir="$dir" -MotionReview -FilmRender=147 >"$dir/reel.log" 2>&1
grep -F 'FilmRender complete frames=510' "$dir/reel.log"
files=("$dir/Saved/Screenshots/Linux"/Take-*.png)
[[ ${#files[@]} -eq 498 ]]
ffmpeg -loglevel error -y -framerate 60 -start_number 12 -i "$dir/Saved/Screenshots/Linux/Take-%04d.png" \
    -vcodec libx264 -threads 6 -preset fast -crf 16 -pix_fmt yuv420p -an -movflags +faststart "$dir/OpenField.mp4"
mkdir -p "${FILM_OUTPUT:-docs/film-room}"
mv "$dir/OpenField.mp4" "${FILM_OUTPUT:-docs/film-room}/"
