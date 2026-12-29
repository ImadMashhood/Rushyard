#!/usr/bin/env bash
# Side by side in time, stacked for phones. Each recorded frame is shown once.
set -euo pipefail
cd "$(dirname "$0")/../../.."
root=$1
font=Unreal/Rushyard/Content/Data
output=docs/screenshots/Pro/Catches/ReceiverBank.mp4
: > "$root/reel.txt"
for case in 1 3 5; do
    case $case in
        1) contact=211; label='AGGRESSIVE     /     HIGH REACH';;
        3) contact=165; label='POSSESSION     /     GATHER';;
        5) contact=195; label='RUN AFTER CATCH     /     LEAD STEP';;
    esac
    inputs=()
    for take in baseline after; do
        inputs+=(-f image2 -c:v rawvideo -pixel_format bgra -video_size 1280x720 -framerate 24 -start_number "$((contact-37))" -i "$root/$take/CatchReel-$case-%03d.bgra")
    done
    title="drawbox=x=20:y=20:w=525:h=80:c=0x0b151e@0.96:t=fill,drawtext=fontfile=$font/Anton.ttf:text='$label':fontsize=26:fontcolor=white:x=36:y=57"
    txt="drawtext=fontfile=$font/Barlow.ttf:fontsize=18:x=36:y=31"
    ffmpeg -v error -y "${inputs[@]}" -filter_complex "[0:v]$title,$txt:text='BEFORE    /    0.4x':fontcolor=white[a];[1:v]$title,$txt:text='NEW    /    0.4x':fontcolor=0xc5fa65[b];[a][b]vstack,scale=960:1080,format=yuv420p[v]" -map '[v]' -frames:v 96 -an -threads 5 -c:v libx264 -crf 17 -preset veryfast "$root/comparison-$case.mp4"
    echo "file 'comparison-$case.mp4'" >> "$root/reel.txt"
done
ffmpeg -v error -y -f concat -safe 0 -i "$root/reel.txt" -c copy -movflags +faststart "$output"
ffprobe -v error -show_entries stream=width,height,duration,nb_frames "$output"
