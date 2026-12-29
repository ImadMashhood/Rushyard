#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$(realpath "$0")")"
export UE_ROOT="${UE_ROOT:-$HOME/UnrealEngine-5.9}"
editor="$UE_ROOT/Engine/Binaries/Linux/UnrealEditor"
project="$PWD/Unreal/Rushyard/Rushyard.uproject"
if ! test -x "$editor"; then
  echo "Set UE_ROOT to the directory containing Engine/Binaries/Linux/UnrealEditor." >&2
  exit 2
fi
bash tools/ue-build.sh
if [[ "${1:-}" == --editor ]]; then
 shift
 exec "$editor" "$project" "$@"
fi
exec tools/field/with-contact.sh "$editor" "$project" -game -YardThrows -windowed -ResX=1600 -ResY=900 -NoSplash "$@"
