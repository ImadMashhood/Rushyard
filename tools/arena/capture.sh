#!/usr/bin/env bash
# Render the six in-world camera paths with the same lighting used in matches.
set -euo pipefail
cd "$(dirname "$0")/../.."
ue="${UE_ROOT:-$HOME/UnrealEngine-5.9}/Engine"
dest="${1:-$PWD/docs/screenshots/Foundry}"
project="$PWD/Unreal/Rushyard"
frames="$project/Saved/Screenshots/LinuxEditor"
mkdir -p "$dest" "$frames"
if compgen -G "$frames/Foundry*.png" > /dev/null; then
    echo "Existing Foundry frames in $frames. Move them before recording another take."
    exit 1
fi
bash tools/ue-build.sh
run_capture() {
    "$ue/Binaries/Linux/UnrealEditor" "$project/Rushyard.uproject" -game -windowed -ResX=1920 -ResY=1080 -UseFixedTimeStep -FPS=30 -nosplash "$1" -sm5 -unattended -nosound -RenderOffscreen -nop4 -noraytracing -NoVSync -NoCrashDialog '-ExecCmds=DisableAllScreenMessages,r.AntiAliasingMethod 2,r.ScreenPercentage 100'
}
run_capture -YardArena
names=(Bowl Sideline Midfield Scoreboard Quarterback Endzone)
for i in "${!names[@]}";do
    mv "$frames/Foundry000$i.png" "$dest/${names[i]}.png"
done
run_capture -YardArenaFilm
take=$(mktemp -d)
mv "$frames"/Foundry*.png "$take/"
echo "Raw frames are in $take"
test -f "$take/Foundry0395.png"
ffmpeg -v error -y -threads 3 -framerate 30 -i "$take/Foundry%04d.png" -an -c:v libx264 -threads 6 -crf 16 -pix_fmt yuv420p -movflags +faststart "$dest/Foundry-Park.mp4"
