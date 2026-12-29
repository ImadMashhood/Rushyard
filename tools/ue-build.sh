#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../Unreal/Rushyard"
export UE_ROOT="${UE_ROOT:-$HOME/UnrealEngine-5.9}"
bash "$UE_ROOT/Engine/Build/BatchFiles/Linux/Build.sh" RushyardEditor Linux Development "-Project=$PWD/Rushyard.uproject" -WaitMutex -NoHotReload
