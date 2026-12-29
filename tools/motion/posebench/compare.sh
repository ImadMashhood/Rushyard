#!/usr/bin/env bash
# Aligned sideline replays. Pass the folder containing the original 60 fps masters.
set -euo pipefail
cd "$(dirname "$0")/../../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
raw=Builds/OneHit/Linux/Rushyard/Saved/CatchReview
dest=docs/screenshots/Pro/Catches
font=Unreal/Rushyard/Content/Data
compare(){
 local key=$1 title=$2 ref=$3 trial=$4 contact=$5
 local box="drawbox=x=22:y=22:w=398:h=86:c=0x0b1117:t=fill"
 local old="$box,drawtext=fontfile=$font/Barlow.ttf:text='BEFORE     /     ONE THIRD SPEED':fontsize=17:fontcolor=white:x=41:y=36"
 local new="$box,drawtext=fontfile=$font/Barlow.ttf:text='LIVE BUILD     /     ONE THIRD SPEED':fontsize=17:fontcolor=0xc5fa65:x=41:y=36"
 local common="drawtext=fontfile=$font/Anton.ttf:text='$title':fontsize=30:fontcolor=white:x=41:y=61,scale=960:540,setsar=1"
 ffmpeg -v error -y -i "$base/$key.mp4" -f image2 -c:v rawvideo -pixel_format bgra -video_size 1280x720 -framerate 20 -start_number "$((contact-34))" -i "$raw/CatchReel-$trial-%03d.bgra" \
  -filter_complex "[0:v]trim=start_frame=$((ref-102)),setpts=PTS-STARTPTS,fps=30,$old,$common[a];[1:v]fps=30,$new,$common[b];[a][b]vstack=shortest=1,format=yuv420p[v]" \
  -map '[v]' -frames:v 138 -an -c:v libx264 -crf 19 -preset veryfast -threads 5 "$tmp/$trial.mp4"
 echo "file '$trial.mp4'" >> "$tmp/list"
}
base=$1
compare Aggressive 'OVER THE SHOULDER' 466 1 211
compare Possession 'POSSESSION' 469 3 165
compare RunAfterCatch 'RUN AFTER CATCH' 469 5 195
ffmpeg -loglevel error -y -f concat -safe 0 -i "$tmp/list" -c copy -movflags +faststart "$dest/CatchComparison.mp4"
