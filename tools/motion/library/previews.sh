#!/usr/bin/env bash
# Cut only existing 30 fps field recordings. No motion synthesis or retiming.
set -eu
cd "$(dirname "$0")/../../.."
mkdir -p AnimationLibrary/{film,thumb,tracks,curves}
for reel in MotionLab FieldTests; do
    start=1
    if [[ "$reel" = FieldTests ]]; then start=7; fi
    ffmpeg -v error -y -i "docs/screenshots/Pro/$reel.mp4" -an -c:v libx264 -threads 4 -crf 16 -preset veryfast -pix_fmt yuv420p -g 72 -sc_threshold 0 -bf 0 -f segment -segment_format_options movflags=+faststart -segment_time 2.4 -segment_start_number "$start" -reset_timestamps 1 "AnimationLibrary/film/%02d.mp4"
done
for v in AnimationLibrary/film/??.mp4; do
    n=$(basename "$v" .mp4)
    test "$(ffprobe -v error -select_streams v:0 -show_entries stream=nb_frames -of csv=p=0 "$v")" = 72
    ffmpeg -loglevel error -y -ss 0.55 -i "$v" -frames:v 1 -vf 'crop=960:550,scale=224:-2' -q:v 3 "AnimationLibrary/thumb/$n.jpg"
done
