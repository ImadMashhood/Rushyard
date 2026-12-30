#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$(realpath "$0")")"
python="${LETTER_PYTHON:-$HOME/.cache/rushyard-athlete/uniforms/venv/bin/python}"
if ! systemctl --user is-active --quiet rushyard-studio.service; then
    systemd-run --user --unit=rushyard-studio --collect --working-directory="$PWD" --property=Restart=on-failure --property=RestartSec=3 "$python" "$PWD/tools/clubhouse/server.py"
fi
for attempt in {1..30};do
    if curl -fsS http://127.0.0.1:8765/api/roster >/dev/null 2>&1;then
        echo 'Roster Studio is running at http://127.0.0.1:8765/'
        if [[ ${1:-} != --server ]];then xdg-open http://127.0.0.1:8765/;fi
        exit 0
    fi
    sleep .25
done
journalctl --user -u rushyard-studio -n 12 --no-pager
exit 1
