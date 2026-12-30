#!/usr/bin/env bash
# Use the separately staged build. The ordinary game stays available for comparison.
set -eu
cd "$(dirname "$(realpath "$0")")"
export RUSH_MOTION_TRIAL=1
exec "./Play Rushyard.sh" -DynamicMotion "$@"
