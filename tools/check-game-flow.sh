#!/usr/bin/env bash
# Exercise the installed development game with its normal contact worker.
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d)
echo "Saving isolated test logs in $work"
for name in training match-squads narrow-practice body-stability field-sequence expression-capture receiver-film receiver-bank pass-practice stride-dynamics kick-motion celebration-ball pad-sweep expression-plan flourish-moves reaction-moves score-moves turf-rut kit-wear match-rules selection context-controls field-pad special-teams practice-series offline-tackle air-dives flight-gloves playbook football-motion catch-read hurdle-handoff interception-shot; do
    "${CXX:-g++}" -std=c++20 -O1 "tools/$name-test.cpp" -o "$work/$name"
    "$work/$name"
done
for size in 7 8; do
    args=(-UseFixedTimeStep -FPS=60 -nullrhi -unattended -nosound -NoCrashDialog -stdout -FullStdOutLogOutput)
    if [[ $size == 8 ]]; then args+=(-NarrowEight); fi
    for check in FrontCheck TrainingCheck SwitchCheck FieldCameraCheck FixtureCheck EmotionCheck; do
        log="$work/$check$size.log"
        timeout 160 "./Play Rushyard.sh" "${args[@]}" -UserDir="$work/$check$size" "-$check" >"$log" 2>&1
        grep -F "$check complete failures=0" "$log" || { grep -F "$check FAIL" "$log"; exit 1; }
    done
    log="$work/flow$size.log"
    timeout 140 ./Play\ Rushyard.sh "${args[@]}" -UserDir="$work/flow$size" -CallCheck >"$log" 2>&1
    grep -F 'CallCheck complete failures=0' "$log" || { grep -F 'CallCheck FAIL' "$log"; exit 1; }
    log="$work/book$size.log"
    # Scripted exchanges isolate the play logic from the physics worker.
    RUSH_CONTACT=off timeout 140 ./Play\ Rushyard.sh "${args[@]}" -UserDir="$work/book$size" -BookCheck >"$log" 2>&1
    grep -F 'Book checks complete failures=0' "$log" || { grep -F 'Book test FAIL' "$log"; exit 1; }
    grep -qF "credited sack for loss" "$log"
    grep -qF "Moss waits for X before contact" "$log"
    grep -qF "crossing Hit Stick waits for X before stomp" "$log"
    log="$work/dive$size.log"
    timeout 175 ./Play\ Rushyard.sh "${args[@]}" -UserDir="$work/dive$size" -YardThrowsCheck -SkillCheck -AirDiveCheck -Covered >"$log" 2>&1
    grep -qF 'Skill reps complete' "$log"
    grep -qF 'Air dive slot=1 user=1 assisted=1' "$log"
    grep -qF 'Air dive slot=9 user=1 assisted=1' "$log"
    grep -qF 'Air dive slot=3 user=1 assisted=0' "$log"
    grep -qF 'Air dive slot=1 user=0 assisted=1' "$log"
    for seat in 1 9; do
        # The catch roll can fail. Actual glove contact must occur.
        grep -qF "Air dive contact slot=$seat " "$log"
    done
    # Every confirmed interception must leave its cinematic and return to play.
    starts=$(grep -cF 'Pick orbit start' "$log" || true)
    stops=$(grep -cF 'Pick orbit finish' "$log" || true)
    [[ $starts -gt 0 && $starts == "$stops" ]]
    echo "${size}v${size} flow, playbook, tap contests, dives and $stops interception shots passed"
done
