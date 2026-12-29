#!/usr/bin/env bash
# Stage the existing before/impact pairs at game resolution.
set -eu
cd "$(dirname "$0")/.."
out=Unreal/Rushyard/Content/Data/ImpactZones
mkdir -p "$out"
for dir in art/Impact12/[0-9][0-9]-*; do
  code=$(basename "$dir" | cut -d- -f1)
  for side in first last;do
    magick "$dir/$side.png" -resize 960x540! -sampling-factor 4:4:4 -quality 94 "$out/$code-$side.jpg"
  done
done
test "$(find "$out" -name '*.jpg' |wc -l)" -eq 24
