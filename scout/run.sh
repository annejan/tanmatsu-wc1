#!/bin/sh
# usage: run.sh 32|64 dos|saga outdir [game arguments]; SCOUT_* pass through (hook.c)
HERE=$(cd "$(dirname "$0")/.." && pwd); B=$1; V=$2; OUT=$3; shift 3
[ $V = dos ] && D=run-DOS || D=run-Kilrathi_Saga
mkdir -p "$OUT"; export SCOUT_OUT=$(cd "$OUT" && pwd) SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy HOME=$SCOUT_OUT
cd "$HERE/gamedata/$D" && exec ${WRAP:-} "$HERE/build$B/wc1-modern" "$@" > "$SCOUT_OUT/out.txt" 2>&1
