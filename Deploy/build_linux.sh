#!/bin/bash
# Builds Cold Gold for Linux (the Steam Deck), runs all checks (every sport, the settings) and packs
# dist/ColdGold-<version>-linux-x86_64.tar.gz (the game, its assets, the player's guide, the credits).
#
#   Deploy/build_linux.sh [build directory]      default: ~/coldgold-build (a Linux file system builds faster)
#
# GLFW needs the X11 development headers (libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev). Where
# they are missing and there is no root (WSL), they come from apt-get download, unpacked into ~/.cache/coldgold-x11:
# GLFW loads the libraries themselves at run time, so the headers are all it needs.
set -e
SRC="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="${1:-$HOME/coldgold-build}"
VERSION=$(sed -n 's/^project( ColdGold VERSION \([0-9.]*\).*/\1/p' "$SRC/CMakeLists.txt")
JOBS=$(( $(nproc) < 8 ? $(nproc) : 8 ))

EXTRA=()
if [ ! -f /usr/include/X11/extensions/Xrandr.h ] || [ ! -f /usr/include/X11/extensions/XInput2.h ] ||
   [ ! -f /usr/include/X11/extensions/Xinerama.h ] || [ ! -f /usr/include/X11/Xcursor/Xcursor.h ]; then
    X11="$HOME/.cache/coldgold-x11"
    if [ ! -f "$X11/usr/include/X11/extensions/XInput2.h" ]; then
        mkdir -p "$X11/debs"
        ( cd "$X11/debs" && apt-get download libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libxfixes-dev \
            libxrender-dev libxext-dev )
        for f in "$X11"/debs/*.deb; do dpkg -x "$f" "$X11"; done
    fi
    EXTRA=( "-DCMAKE_PREFIX_PATH=$X11/usr" "-DCMAKE_C_FLAGS=-I$X11/usr/include" "-DCMAKE_CXX_FLAGS=-I$X11/usr/include" )
fi

nice -n 10 cmake -S "$SRC" -B "$BUILD" -DCMAKE_BUILD_TYPE=Release -DCOLDGOLD_BIN_DIR="$SRC/bin/linux" "${EXTRA[@]}" > /dev/null
nice -n 10 cmake --build "$BUILD" -j "$JOBS" > "$BUILD/build.log" 2>&1 || { grep -E "error" "$BUILD/build.log" | head -40; exit 1; }
"$BUILD/ColdGold" --sim --check > "$BUILD/sim.log" || { cat "$BUILD/sim.log"; exit 1; }
tail -1 "$BUILD/sim.log"

NAME="ColdGold-$VERSION-linux-x86_64"
STAGE="$BUILD/stage/$NAME"
rm -rf "$BUILD/stage"
mkdir -p "$STAGE"
cp "$BUILD/ColdGold" "$STAGE/"
strip "$STAGE/ColdGold"
cp -r "$SRC/assets" "$STAGE/"
cp "$SRC/docs/README-player.txt" "$STAGE/README.txt"
cp "$SRC/docs/CREDITS.txt" "$STAGE/"
mkdir -p "$SRC/dist"
tar -C "$BUILD/stage" -czf "$SRC/dist/$NAME.tar.gz" "$NAME"
echo "$SRC/dist/$NAME.tar.gz"
