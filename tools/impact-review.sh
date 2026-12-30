#!/usr/bin/env bash
# Capture the solver replay and the fixed-load hardware test on the installed rig.
set -euo pipefail
cd "$(dirname "$0")/.."
dir="${1:-$(mktemp -d)}"
dir="$(realpath "$dir")"
if [[ ${2:-} != --encode-only ]];then
    source tools/field/env.sh
    mkdir -p "$dir/Saved"
    "$py" tools/field/test_equipment.py --film "$dir/Saved/GearContact.bin"
    for shot in GearContact GearFilm;do
        timeout 180 Builds/OneHit/Linux/Rushyard.sh -YardThrows -YardKitCheck -GearCheck "-$shot" \
            -sm5 -noraytracing -windowed -ResX=1280 -ResY=720 -RenderOffScreen -NoSplash \
            -UseFixedTimeStep -FPS=60 -unattended -nosound -NoCrashDialog -stdout -FullStdOutLogOutput \
            -UserDir="$dir" >"$dir/$shot.log" 2>&1
    done
    if grep -F 'GearCheck FAIL' "$dir/GearFilm.log"; then exit 1; fi
    grep -qF 'GearCheck PASS drips and pools expire' "$dir/GearFilm.log"
fi
frames="$dir/Saved/Screenshots/Linux"
bold="Unreal/Rushyard/Content/Data/Anton.ttf"
reg="Unreal/Rushyard/Content/Data/Barlow.ttf"
mkdir -p outputs
ffmpeg -y -loglevel error -framerate 24 -start_number 0 -i "$frames/Contact%03d.png" \
    -framerate 20 -start_number 1 -i "$frames/Gear%03d.png" -filter_complex "
    [0:v]trim=end_frame=86,setpts=PTS-STARTPTS,fps=60,pad=1280:808:0:0:0x0b111a,
    drawtext=fontfile=$bold:text='01    SHOULDER CONTACT':fontsize=30:x=34:y=748:fontcolor=0xddff36,
    drawtext=fontfile=$reg:text='Isolated ragdoll test    /    10x slow motion':fontsize=25:x=w-tw-34:y=751:fontcolor=white[a];
    [1:v]trim=end_frame=149,setpts=PTS-STARTPTS,fps=60,pad=1280:808:0:0:0x0b111a,
    drawtext=fontfile=$bold:text='02    PAD RECOIL':fontsize=30:x=34:y=748:fontcolor=0xddff36:enable='lt(t,0.85)',
    drawtext=fontfile=$bold:text='03    HELMET FLEX':fontsize=30:x=34:y=748:fontcolor=0xddff36:enable='between(t,0.85,2.03)',
    drawtext=fontfile=$bold:text='04    FACEGUARD RELEASE':fontsize=30:x=34:y=748:fontcolor=0xddff36:enable='between(t,2.04,3.68)',
    drawtext=fontfile=$bold:text='05    VISOR RELEASE':fontsize=30:x=34:y=748:fontcolor=0xddff36:enable='between(t,3.69,5.48)',
    drawtext=fontfile=$bold:text='06    HELMET RELEASE':fontsize=30:x=34:y=748:fontcolor=0xddff36:enable='gte(t,5.49)',
    drawtext=fontfile=$reg:text='Controlled impacts    /    3x slow motion':fontsize=25:x=w-tw-34:y=751:fontcolor=white[b];
    [a][b]concat=n=2:v=1:a=0,format=yuv420p[out]" -map '[out]' -c:v libx264 -preset fast \
    -crf 16 -threads 5 -movflags +faststart 'outputs/Rushyard Equipment.mp4'
