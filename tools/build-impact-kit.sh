#!/usr/bin/env bash
# Build and import the 16 articulated equipment variants in their own Unreal folder.
set -euo pipefail
cd "$(dirname "$0")/.."
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
export PLAYER_PYTHON="${PLAYER_PYTHON:-python3}"
if [[ ${1:-} != --import-only ]];then
    "$PLAYER_PYTHON" -c 'import bpy,numpy'
    printf '%s\n' {0..3}{0..3} | xargs -P 3 -n1 bash -ec '
        "$PLAYER_PYTHON" tools/athlete.py --pro --impact --team "${1:0:1}" --build "${1:1:1}"
    ' _
    "$PLAYER_PYTHON" tools/check_physiques.py art/pro/impact
fi
export RUSH_IMPACT_KIT=1
"${UE_ROOT:-$HOME/UnrealEngine-5.9}/Engine/Binaries/Linux/UnrealEditor" "$PWD/Unreal/Rushyard/Rushyard.uproject" \
    -run=pythonscript -script="$PWD/tools/import_south.py" -unattended -nullrhi -nop4 -nosplash \
    -stdout -FullStdOutLogOutput -ExecCmds="Interchange.FeatureFlags.Import.FBX 0"
