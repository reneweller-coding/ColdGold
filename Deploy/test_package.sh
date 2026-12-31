#!/usr/bin/env bash
# Starts a Linux package once (WSL with WSLg, or Linux) as a stranger would: unpacked into ~/coldgold_package_test, in a folder
# with a space and an umlaut, with an empty data folder, hidden and muted. Two runs: the menu and a downhill run. Each must
# end by itself with 0, draw its picture (not black), miss no file and read nothing from the source tree.
#
#   bash Deploy/test_package.sh dist/ColdGold-<version>-linux-x86_64.tar.gz
set -u
tgz="$1"
dir="$HOME/coldgold_package_test"
rm -rf "$dir" && mkdir -p "$dir" && tar -C "$dir" -xzf "$tgz" || { echo "unpacking failed"; exit 1; }
mv "$dir"/ColdGold-*-linux-x86_64 "$dir/Müller Spiele" || exit 1
game="$dir/Müller Spiele"
for f in ColdGold README.txt CREDITS.txt assets/fonts/Barlow-OFL.txt assets/models/quaternius/LICENSE.txt; do
    [ -f "$game/$f" ] || { echo "not in the package: $f"; exit 1; }
done
if ldd "$game/ColdGold" | grep -q "not found"; then ldd "$game/ColdGold" | grep "not found"; exit 1; fi
export XDG_CONFIG_HOME="$dir/Daten ü"
mkdir -p "$XDG_CONFIG_HOME"
cd /
run() {   # name, arguments
    local name="$1"; shift
    timeout 170 nice -n 15 "$game/ColdGold" --mute --size 1280x720 --screenshot "$dir/$name.png" "$@" > "$dir/$name.log" 2>&1
    local code=$?
    [ $code -eq 0 ] || { echo "$name: it ended with $code"; tail -5 "$dir/$name.log"; return 1; }
    [ -f "$dir/$name.png" ] && [ "$(stat -c %s "$dir/$name.png")" -gt 200000 ] || { echo "$name: no picture (or a black one)"; return 1; }
    ! grep -E "Failed to|are missing|not found" "$dir/$name.log" | head -5 | grep . || return 1
    ! grep -E "Games/SkiJump/assets" "$dir/$name.log" | head -2 | grep . || { echo "$name: reads from the source tree"; return 1; }
}
run menu --shot-at 4 --quit-after 5 || exit 1
run downhill --sport 1 --demo --shot-at 8 --quit-after 9 || exit 1
[ -d "$XDG_CONFIG_HOME/coldgold" ] || { echo "no data folder"; exit 1; }
echo "the Linux package starts: $dir/menu.png, downhill.png"
