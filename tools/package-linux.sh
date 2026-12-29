#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
export UE_ROOT="${UE_ROOT:-$HOME/UnrealEngine-5.9}"
mkdir -p Builds
bash "$UE_ROOT/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun -project="$PWD/Unreal/Rushyard/Rushyard.uproject" \
 -nop4 -platform=Linux -clientconfig=Development -build -cook -stage -pak -archive -archivedirectory="$PWD/Builds/OneHit" -map=/Engine/Maps/Entry -unattended -utf8output
cp README.md art/helmet-credit.txt Unreal/Rushyard/Content/Data/*LICENSE.txt Builds/OneHit/Linux/
