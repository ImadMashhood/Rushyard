#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")"
port=${PORT:-8764}
echo "Open http://127.0.0.1:$port in your browser."
exec python3 -m http.server "$port" --bind 127.0.0.1 --directory docs/film-room
