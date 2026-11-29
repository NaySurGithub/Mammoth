#!/bin/sh
# runs MammothLauncher.exe in the wine prefix the game runs in
# usage: Mammoth.Tools/wine/launch.sh [--uninject]
#   MAMMOTH_DIST        the dist folder, build/dist otherwise
#   MAMMOTH_WINE        the wine binary, found from the running wineserver otherwise
#   MAMMOTH_WINEPREFIX  the prefix, read from the running wineserver otherwise

set -eu

dist="${MAMMOTH_DIST:-$(cd "$(dirname "$0")/../.." && pwd)/build/dist}"
launcher="$dist/MammothLauncher.exe"
if [ ! -f "$launcher" ]; then
    echo "no launcher at $launcher, build first" >&2
    exit 1
fi

server="$(pgrep -x wineserver | head -n 1 || true)"
if [ -z "$server" ] && { [ -z "${MAMMOTH_WINE:-}" ] || [ -z "${MAMMOTH_WINEPREFIX:-}" ]; }; then
    echo "no wineserver is running, start Minecraft first" >&2
    exit 1
fi

wine="${MAMMOTH_WINE:-$(dirname "$(ps -o command= -p "$server" | sed 's| *$||')")/wine}"
# ps prints the env space separated and the prefix has spaces: it ends at the next NAME=
prefix="${MAMMOTH_WINEPREFIX:-$(ps eww -o command= -p "$server" | perl -ne 'print $1 if /WINEPREFIX=(.+?)(?= [A-Z_][A-Z0-9_]*=|$)/')}"

WINEPREFIX="$prefix" WINEDEBUG=-all "$wine" "$launcher" "$@"
