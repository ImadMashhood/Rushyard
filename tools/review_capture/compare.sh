#!/usr/bin/env bash
# First capture -SignatureIndex=9 -KickGEM in gem/, then the default reel here.
set -euo pipefail
dir="${1:?pass the SignatureReview folder}"
out="${2:?pass an output MP4 path}"
function read_take() {
    local i
    for i in $(seq -f '%03g' 24 153) $(seq -f '%03g' 35 89); do
        cat "$dir/$1/Take-9-$i.bgra"
    done
}
font=$(fc-match 'Noto Sans:style=Bold' -f '%{file}')
raw=(-f rawvideo -pixel_format bgra -video_size 1280x720 -framerate 60)
ffmpeg -y -v error "${raw[@]}" -i <(read_take .) "${raw[@]}" -i <(read_take gem) \
  -filter_complex "
  [0:v]scale=960:540,pad=960:600:0:60:color=0x101820,
  drawtext=fontfile=$font:fontsize=30:fontcolor=0xbfff51:x=24:y=9:text='01    RTMPose    /    game default'[top];
  [1:v]scale=960:540,pad=960:600:0:60:color=0x101820,
  drawtext=fontfile=$font:fontsize=30:fontcolor=0x69dcff:x=24:y=9:text='02    NVIDIA GEM-X'[bottom];
  [top][bottom]vstack,drawtext=fontfile=$font:fontsize=25:fontcolor=white:x=w-tw-24:y=14:text='SLOW REPLAY':enable='gte(n,130)',
  setpts='if(lt(N,130),N,130+(N-130)*4)/(60*TB)',fps=60,format=yuv420p" \
  -an -c:v libx264 -crf 16 -threads 5 -preset veryfast -movflags +faststart \
  -metadata comment="Motion adapted from Dropkick - pro wrestling move by ROEwrestling (CC BY 3.0), https://commons.wikimedia.org/wiki/File:Dropkick_-_pro_wrestling_move.webm" "$out"
