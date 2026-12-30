#!/usr/bin/env bash
# Cross-build a Windows launcher with the packaged game appended as a tarball.
set -euo pipefail
cd "$(dirname "$0")/../.."
root="$PWD"
game="$root/Builds/OneHit/Linux"
out="$root/Builds/WindowsWSL"
mkdir -p "$out"
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT
test -x "$game/Rushyard/Binaries/Linux/rushyard-link"
test -x "$game/Rushyard/Binaries/Linux/Rushyard"
for song in GHOST 'POP YA CHEST' Godspeed THIEVEN; do
  cmp "$game/Rushyard/Content/League/MenuMusic/$song.pcm" "Unreal/Rushyard/Content/League/MenuMusic/$song.pcm"
done
tar --exclude='*.debug' --exclude='*.sym' --exclude='*/Saved' --exclude='Names.tsv' \
    --owner=0 --group=0 --sort=name --mtime='@0' -cf - \
    -C "$game" Engine Rushyard Rushyard.sh Anton-LICENSE.txt Barlow-LICENSE.txt NOTICES.txt helmet-credit.txt \
    -C "$root/tools/windows" play.sh | gzip -1n > "$temp/game.tar.gz"
hash=$(sha256sum "$temp/game.tar.gz" | cut -d' ' -f1)
size=$(stat -c%s "$temp/game.tar.gz")
GOOS=windows GOARCH=amd64 CGO_ENABLED=0 go build -trimpath \
  -ldflags "-s -w -X main.payloadHash=$hash -X main.payloadSize=$size" \
  -o "$temp/launcher.exe" ./tools/windows/launcher.go
cat "$temp/launcher.exe" "$temp/game.tar.gz" > "$out/Rushyard-Windows-WSL.exe.tmp"
mv "$out/Rushyard-Windows-WSL.exe.tmp" "$out/Rushyard-Windows-WSL.exe"
cd "$out"
sha256sum Rushyard-Windows-WSL.exe | tee SHA256SUMS.txt
