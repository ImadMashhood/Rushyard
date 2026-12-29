#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
"${UE_ROOT:-$HOME/UnrealEngine-5.9}/Engine/Binaries/Linux/UnrealEditor" "$PWD/Unreal/Rushyard/Rushyard.uproject" -run=pythonscript -script="$PWD/tools/arena/import.py" -unattended -nullrhi -nop4 -nosplash -stdout -FullStdOutLogOutput -NoCrashDialog
