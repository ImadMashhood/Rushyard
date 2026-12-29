#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
bash tools/ue-build.sh
setsid --wait "${UE_ROOT:-$HOME/UnrealEngine-5.9}/Engine/Binaries/Linux/UnrealEditor" "$PWD/Unreal/Rushyard/Rushyard.uproject" -game -windowed -ResX=640 -ResY=360 -NoSplash -YardAudit -unattended -nosound -nullrhi -stdout -FullStdOutLogOutput
