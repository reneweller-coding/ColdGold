#!/usr/bin/env bash
# Cold Gold: frame times of every discipline at each graphics level (high, medium, low), the computer playing.
# On the Steam Deck (desktop mode, Konsole):  bash tools/bench.sh ./ColdGold 20 1280x800
exe="${1:-bin/linux/ColdGold}"; seconds="${2:-20}"; size="${3:-1280x800}"
declare -A names=( [0]="ski jumping" [1]="downhill" [2]="bobsleigh" [3]="curling" [6]="biathlon" )
for g in 2 1 0; do
    for s in 0 1 2 3 6; do
        line=$( "$exe" --sport "$s" --demo --mute --bench --graphics "$g" --quit-after "$seconds" --size "$size" 2>/dev/null | grep '^BENCH' | tail -1 )
        printf '%-12s graphics %s: %s\n' "${names[$s]}" "$g" "${line#BENCH }"
    done
done
