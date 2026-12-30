#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
export UE_ROOT="${UE_ROOT:-$HOME/UnrealEngine-5.9}"
archive=Builds/OneHit
if [[ ${RUSH_MOTION_TRIAL:-0} == 1 ]]; then archive=Builds/Motion; fi
mkdir -p Builds
cargo build --locked --release --manifest-path tools/match-link/Cargo.toml --target-dir tools/match-link/target
bash "$UE_ROOT/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun -project="$PWD/Unreal/Rushyard/Rushyard.uproject" \
 -nop4 -platform=Linux -clientconfig=Development -build -cook -stage -pak -archive -archivedirectory="$PWD/$archive" -map=/Engine/Maps/Entry -unattended -utf8output
cp README.md art/helmet-credit.txt Unreal/Rushyard/Content/Data/*LICENSE.txt "$archive/Linux/"
install -m755 tools/match-link/target/release/rushyard-link "$archive/Linux/Rushyard/Binaries/Linux/rushyard-link"
