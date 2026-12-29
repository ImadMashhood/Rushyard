#!/usr/bin/env bash
set -eu
cd "$(dirname "$(realpath "$0")")"
exec "./Play Rushyard.sh" -NarrowEight "$@"
