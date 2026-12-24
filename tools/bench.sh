#!/usr/bin/env bash
# Cold Gold: frame times of every discipline at each graphics level (high, medium, low), the computer playing.
# On the Steam Deck (desktop mode, Konsole):  bash tools/bench.sh ./ColdGold 20 1280x800 ["1 16 22"] ["2 1"]
#                                             (the sports' numbers and the levels: all without them)
exe="${1:-bin/linux/ColdGold}"; seconds="${2:-20}"; size="${3:-1280x800}"
declare -A names=( [0]="ski jumping" [1]="downhill" [2]="bobsleigh" [3]="curling" [4]="giant slalom" [5]="skeleton" [6]="biathlon" [9]="luge"
    [11]="slalom" [12]="parallel" [13]="ski cross" [14]="speed skating" [15]="short track" [16]="aerials" [17]="moguls" [18]="ski mountaineering"
    [19]="eisstock" [21]="ski sprint" [22]="big air" [23]="halfpipe" [25]="snowboard cross" [26]="slopestyle" [27]="figure skating" )
sports="${4:-0 1 2 3 4 5 6 9 11 12 13 14 15 16 17 18 19 21 22 23 25 26 27}"
for g in ${5:-2 1 0}; do
    for s in $sports; do
        line=$( "$exe" --sport "$s" --demo --mute --bench --graphics "$g" --quit-after "$seconds" --size "$size" 2>/dev/null | grep '^BENCH' | tail -1 )
        printf '%-18s graphics %s: %s\n' "${names[$s]}" "$g" "${line#BENCH }"
    done
done
