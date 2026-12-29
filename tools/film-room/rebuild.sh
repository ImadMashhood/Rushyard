#!/usr/bin/env bash
# Run after installing a Linux Development build. Keeps captures outside game saves.
set -euo pipefail
cd "$(dirname "$0")/../.."
base=$(mktemp -d "${TMPDIR:-/tmp}/rushyard-film-XXXXXXXX")
echo "Saving isolated review takes under $base"
capture(){
    local label=$1
    shift
    timeout 540 ./Play\ Rushyard.sh -UseFixedTimeStep -FPS=60 -nullrhi -unattended -nosound -NoCrashDialog \
        -stdout -FullStdOutLogOutput -UserDir="$base/$label" "$@" >"$base/$label.log" 2>&1
    if [[ "$label" == receivers ]];then
        test "$(grep -c 'Film catch saved' "$base/$label.log")" = 24
        return
    fi
    grep -E 'MotionReview complete|CallCheck complete failures=0|Book checks complete failures=0' "$base/$label.log"
}
capture controlled -MotionReview
capture seven -Tape -CallCheck
capture eight -NarrowEight -Tape -CallCheck
capture book -Tape -BookCheck
capture receivers -YardThrowsCheck -CatchGrid -FilmCatches
source tools/field/env.sh
"$py" tools/film-room/build.py "$base"/{controlled,seven,eight,book,receivers}/Saved/Film
python3 tools/film-room/audit.py
python3 tools/motion/sequence_check.py "$base/controlled/Saved/Film" --check --clips 1 2 3 4 5 6 7 8 9 10 11 148
"$py" tools/motion/expression_check.py "$base/controlled/Saved/Film"
"$py" tools/motion/posebench/grip_audit.py "$base/receivers/Saved/Film" --require-complete --check-poses
