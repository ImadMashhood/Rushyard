#!/usr/bin/env bash
# Assemble four views rendered with -Film. Uses the same project SFX as the drill.
set -euo pipefail
cd "$(dirname "$(realpath "$0")")/../.."
cache="${1:-$HOME/.cache/rushyard-athlete/field}"
out=docs/screenshots/Field
mkdir -p "$out"
snd=Unreal/Rushyard/Content/Data
ffmpeg -hide_banner -loglevel error -y \
 -framerate 30 -i "$cache/wide/Play%03d.png" -framerate 30 -i "$cache/chase/Play%03d.png" \
 -framerate 15 -i "$cache/close/Play%03d.png" -framerate 30 -i "$cache/left/Play%03d.png" \
 -stream_loop 3 -i "$snd/crowd.wav" -i "$snd/catch.wav" -i "$snd/hit.wav" \
 -filter_complex "
 [0:v]trim=end_frame=52,tpad=start_mode=clone:start=30,setpts=PTS-STARTPTS,fps=30[a];
 [1:v]trim=start_frame=52,setpts=PTS-STARTPTS,fps=30[b];
 [2:v]fps=30,drawbox=x=1040:y=649:w=210:h=39:color=0x061621@0.94:t=fill,drawtext=fontfile=Unreal/Rushyard/Content/Data/Anton.ttf:text='REPLAY    /    HALF SPEED':fontsize=19:fontcolor=0xbafa4c:x=1058:y=660[c];
 [3:v]fps=30[d];
 [a][b][c][d]concat=n=4:v=1:a=0,format=yuv420p[v];
 [4:a]volume=0.34,afade=in:d=0.3,afade=out:st=23:d=1[amb];
 [5:a]volume=0.58,asplit=6[c1][c2][c3][c4][c5][c6];
 [c1]adelay=1367:all=1[g1];[c2]adelay=2233:all=1[g2];[c3]asetrate=38000,adelay=7200:all=1[g3];[c4]asetrate=38000,adelay=8933:all=1[g4];[c5]adelay=17767:all=1[g5];[c6]adelay=18633:all=1[g6];
 [6:a]volume=0.8,asplit=3[h1][h2][h3];[h1]adelay=4467:all=1[f1];[h2]asetrate=34000,adelay=13400:all=1[f2];[h3]adelay=21367:all=1[f3];
 [amb][g1][g2][g3][g4][g5][g6][f1][f2][f3]amix=inputs=10:normalize=0,alimiter=limit=0.94[aud]" \
 -map '[v]' -map '[aud]' -shortest -c:a aac -b:a 160k -c:v libx264 -threads 5 -crf 16 -preset fast -movflags +faststart "$out/Breakaway.mp4"
cp "$cache/close/Play083.png" "$out/Runner.png"
cp "$cache/wide/Play000.png" "$out/Formation.png"
