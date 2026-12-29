#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
src=art/Impact12/01-skull/Uploaded-Scan.mp4
dest=Unreal/Rushyard/Content/Data/ImpactCut
mkdir -p "$dest"
# Source frames 28..65 run at the replay's 30 Hz. Retain pitch in the stereo cut.
ffmpeg -v error -y -i "$src" -an -vf 'trim=start_frame=28:end_frame=66,setpts=PTS-STARTPTS' \
    -fps_mode passthrough -q:v 2 -pix_fmt yuvj444p "$dest/%02d.jpg"
ffmpeg -v error -y -i "$src" -vn -af 'atrim=start=1.166667:end=2.75,asetpts=PTS-STARTPTS,atempo=1.25,apad,atrim=end_sample=60800,afade=t=in:d=0.015,afade=t=out:st=1.11:d=0.15,volume=0.55' \
    -ar 48000 -ac 2 -f s16le "$dest/stereo.pcm"
test "$(stat -c %s "$dest/stereo.pcm")" = 243200
test -s "$dest/38.jpg"
