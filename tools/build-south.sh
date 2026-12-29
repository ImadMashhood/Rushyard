#!/usr/bin/env bash
# Rebuild Blender sources, game meshes, uniform lettering and helmet materials.
set -euo pipefail
cd "$(dirname "$0")/.."
editor="${UE_ROOT:-$HOME/UnrealEngine-5.9}/Engine/Binaries/Linux/UnrealEditor"
player="${PLAYER_PYTHON:-python3}"
letters="${LETTER_PYTHON:-$player}"
if [[ ${1:-} != --import-only ]];then
    "$player" -c 'import bpy,numpy'
    "$letters" -c 'import shapely,fontTools'
    for team in {0..3};do
        for build in {0..3};do
            "$player" tools/athlete.py --pro --team "$team" --build "$build"
        done
    done
    "$player" tools/check_physiques.py
fi
"$letters" tools/lettering.py
cp art/identity/{crests,cougars}.png Unreal/Rushyard/Content/Data/
"$editor" "$PWD/Unreal/Rushyard/Rushyard.uproject" -run=pythonscript -script="$PWD/tools/import_south.py" \
    -unattended -nullrhi -nop4 -nosplash -stdout -FullStdOutLogOutput -ExecCmds="Interchange.FeatureFlags.Import.FBX 0"
