#!/bin/sh
# update_smoke.sh IMAGE : an AppImage finds a newer one in a list on this computer, brings it in with its own button, puts it in its place and starts it. Needs python3, and curl or wget.
set -eu; command -v curl > /dev/null || command -v wget > /dev/null || { echo "needs curl or wget, as the app does"; exit 1; }
A=$(realpath "$1"); H=$(mktemp -d); mkdir "$H/srv" "$H/d"; cp "$A" "$H/Drawslop.AppImage"; cp "$A" "$H/srv/N.AppImage"; echo NEWER >> "$H/srv/N.AppImage"; chmod 755 "$H/Drawslop.AppImage"; P=8098
echo "appimage-$(uname -m) 0.1.99999 $(sha256sum "$H/srv/N.AppImage" | cut -d' ' -f1) http://127.0.0.1:$P/N.AppImage" > "$H/srv/latest.txt"
python3 -m http.server $P --bind 127.0.0.1 --directory "$H/srv" > /dev/null 2>&1 & S=$!; trap 'kill $S 2>/dev/null || true; rm -rf "$H"' EXIT; sleep 2
tap() { printf '10 0 1 0 %s %s 0\n1 0 1 0 %s %s 0.5\n3 0 1 0 %s %s 0.5\nwait 600\n' "$1" "$2" "$1" "$2" "$1" "$2"; }
press() { printf '99 0 0 0 0 0 0 %s\nwait 700\n' "$1"; } # a button by its number in the app, wherever it is
{ echo "wait 1500"; press 5; press 617; echo "wait 3000"; press 617; echo "wait 6000"; press 617; echo "wait 3000"; } > "$H/s"
HOME="$H" DS_VERSION=0.1.1 DS_REAL=1 DS_DATA="$H/d" DS_SIZE=1280x800x1 DS_SCRIPT="$H/s" DS_UPDATE="http://127.0.0.1:$P/latest.txt" APPIMAGE_EXTRACT_AND_RUN=1 timeout 60 "$H/Drawslop.AppImage" >> "$H/log" 2>&1 || { tail -20 "$H/log"; echo "it ended wrong"; exit 1; }
[ "$(tail -c 6 "$H/Drawslop.AppImage")" = NEWER ] || { tail -20 "$H/log"; echo "the newer one is not in its place"; exit 1; }
i=0; while [ "$(grep -c 'graphics ' "$H/log")" -lt 2 ]; do i=$((i+1)); [ $i -lt 40 ] || { tail -20 "$H/log"; echo "it did not start again"; exit 1; }; sleep .5; done; sleep 1
[ ! -e "$H/Drawslop.AppImage.new" ] || { echo "something was left behind"; exit 1; }; echo "the AppImage brought in the newer one and started it"
