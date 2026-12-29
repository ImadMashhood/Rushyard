#!/usr/bin/env bash
# Record the packaged practice and a second, sideline take of each identical rep.
set -euo pipefail
cd "$(dirname "$0")/../.."
src=Builds/OneHit/Linux/Rushyard/Saved/Screenshots/Linux
ext=png
format=()
flags=()
if [[ ${RAW_REEL:-0} == 1 ]]; then
    src=Builds/OneHit/Linux/Rushyard/Saved/CatchReview
    ext=bgra
    format=(-f image2 -c:v rawvideo -pixel_format bgra -video_size 1280x720)
    flags=(-RawReel)
fi
dest=docs/screenshots/Pro/Catches
mkdir -p "$dest"
log="$dest/capture.log"
if [[ ${1:-} != --encode ]]; then
    "./Play Throwing Practice.sh" -UseFixedTimeStep -FPS=60 -unattended -nosound -NoCrashDialog \
        -stdout -FullStdOutLogOutput -YardThrowsFilm -CatchReel "${flags[@]}" -RenderOffscreen >"$log" 2>&1
    grep 'Throwing FINAL completions=6 attempts=6' "$log"
fi
# Full-speed gameplay, then 120 sideline ticks at one third speed.
encode() {
    local i=$1 name=$2 color=$3 title=$4
    local prefix=${5:-CatchReel} start=$6
    local tag="drawbox=x=32:y=32:w=359:h=68:c=0x08101b@0.92:t=fill,drawbox=x=32:y=32:w=5:h=68:c=0x${color}:t=fill"
    local font=Unreal/Rushyard/Content/Data
    tag+=",drawtext=fontfile=$font/Barlow.ttf:text='SIDELINE REPLAY    /    1/3 SPEED':fontcolor=0x${color}:fontsize=14:x=53:y=42"
    tag+=",drawtext=fontfile=$font/Anton.ttf:text='$title':fontcolor=white:fontsize=22:x=52:y=64"
    ffmpeg -v error -y -threads 3 "${format[@]}" -framerate 60 -start_number 12 -i "$src/$prefix-$i-%03d.$ext" \
        -threads 3 "${format[@]}" -framerate 20 -start_number "$start" -i "$src/$prefix-$((i+1))-%03d.$ext" \
        -filter_complex "[0:v]trim=end_frame=304,setpts=PTS-STARTPTS,fps=60,format=yuv420p[a];[1:v]trim=end_frame=120,setpts=PTS-STARTPTS,fps=60,format=yuv420p,$tag[b];[a][b]concat=n=2:v=1:a=0[v]" \
        -map '[v]' -an -c:v libx264 -threads 4 -preset veryfast -crf 17 -pix_fmt yuv420p -movflags +faststart "$dest/$name.mp4"
    test "$(ffprobe -v error -select_streams v -show_entries stream=nb_frames -of csv=p=0 "$dest/$name.mp4")" = 664
}
case "${2:-all}" in
    all|aggressive) encode 0 Aggressive ffd140 'AGGRESSIVE    /    LOB' "${3:-CatchReel}" 154 ;;
esac
case "${2:-all}" in
    all|possession) encode 2 Possession 81ef78 'POSSESSION    /    BULLET' CatchReel 110 ;;
esac
case "${2:-all}" in
    all|run) encode 4 RunAfterCatch 48daff 'RUN AFTER CATCH    /    TOUCH' CatchReel 140 ;;
esac
if [[ ${2:-all} == all || ${2:-} == mobile ]]; then
    ffmpeg -v error -y -i "$dest/Possession.mp4" \
        -filter_complex "[0:v]trim=start_frame=34:end_frame=200,setpts=PTS-STARTPTS[a];[0:v]trim=start_frame=346:end_frame=587,setpts=PTS-STARTPTS[b];[a][b]concat=n=2:v=1:a=0,fps=30[v]" \
        -map '[v]' -an -c:v libx264 -threads 4 -preset veryfast -crf 20 -pix_fmt yuv420p -movflags +faststart "$dest/SecureLanding.mp4"
    # Keep the three 60 Hz masters. Make a lighter version for mobile playback.
    ffmpeg -v error -y -i "$dest/Aggressive.mp4" -i "$dest/RunAfterCatch.mp4" -i "$dest/Possession.mp4" \
        -filter_complex "[0:v]trim=start_frame=28,setpts=PTS-STARTPTS[a];[1:v]trim=start_frame=26,setpts=PTS-STARTPTS[b];[2:v]trim=start_frame=34:end_frame=200,setpts=PTS-STARTPTS[c];[2:v]trim=start_frame=346:end_frame=587,setpts=PTS-STARTPTS[d];[a][b][c][d]concat=n=4:v=1:a=0,fps=30[v]" -map '[v]' -an \
        -c:v libx264 -crf 22 -preset fast -pix_fmt yuv420p -movflags +faststart "$dest/CatchChoices.mp4"
fi
