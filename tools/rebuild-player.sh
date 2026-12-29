#!/usr/bin/env bash
# Regenerate the player, runtime prints and Unreal content from project sources.
set -euo pipefail
cd "$(dirname "$0")/.."
editor="${UE_ROOT:-$HOME/UnrealEngine-5.9}/Engine/Binaries/Linux/UnrealEditor"
project="$PWD/Unreal/Rushyard/Rushyard.uproject"
python="${PLAYER_PYTHON:-python3}"
test -x "$editor" || { echo "Set UE_ROOT to the Unreal Engine install directory." >&2; exit 2; }
"$python" -c 'import bpy, numpy, fontTools, shapely'
"$python" tools/athlete.py
"$python" tools/athlete.py --pro
"$python" tools/lettering.py
"$python" tools/shell_patch.py
for importer in player_import helmet_import; do
 "$editor" "$project" -run=pythonscript -script="$PWD/tools/$importer.py" \
   -unattended -nullrhi -nop4 -nosplash -stdout -FullStdOutLogOutput \
   -ExecCmds="Interchange.FeatureFlags.Import.FBX 0"
done
bash tools/motion/import-pro.sh
