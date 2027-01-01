#!/bin/sh
# update_try.sh APP FOLDER : an older copy of the app finds a newer one in a list on this computer, brings it in with its own button, puts it in its place and starts it. Pictures of the menu go to FOLDER.
set -eu
A=$(cd "$1"; pwd); mkdir -p "$2"; O=$(cd "$2"; pwd); T=$(cd "$(mktemp -d)"; pwd -P); I=$T/Applications/Drawslop.app
trap 'pkill -9 -f "$I/Contents/MacOS/Drawslop" 2>/dev/null || true; rm -rf "$T"' EXIT; mkdir -p "$T/Applications" "$T/new" "$T/data"
as() { ditto "$A" "$2"; plutil -replace CFBundleVersion -string "$1" "$2/Contents/Info.plist"; plutil -replace CFBundleShortVersionString -string "$1" "$2/Contents/Info.plist"; codesign --force --sign - --timestamp=none "$2" 2>/dev/null; }
is() { plutil -extract CFBundleVersion raw "$I/Contents/Info.plist" 2>/dev/null || echo none; }
as 0.1.1 "$I"; as 0.1.2 "$T/new/Drawslop.app"; (cd "$T/new"; ditto -c -k --keepParent Drawslop.app "$T/new.zip")
echo "mac 0.1.2 $(shasum -a 256 "$T/new.zip" | cut -d' ' -f1) file://$T/new.zip" > "$T/latest.txt"
S=${SCALE:-$(osascript -l JavaScript -e 'ObjC.import("AppKit"); $.NSScreen.mainScreen.backingScaleFactor')}
tap() { awk -v s="$S" -v x="$1" -v y="$2" 'BEGIN{printf "10 0 1 0 %g %g 0\n1 0 1 0 %g %g 0.5\n3 0 1 0 %g %g 0.5\nwait 700\n",x*s,y*s,x*s,y*s,x*s,y*s}'; }
press() { printf '99 0 0 0 0 0 0 %s\nwait 700\n' "$1"; } # a button by its number in the app, wherever it is
{ echo "wait 5000"; press 5; echo "snap $O/update-1.png"; press 617; echo "wait 4000"; echo "snap $O/update-2.png"; press 617; echo "wait 9000"; echo "snap $O/update-3.png"; press 617; echo "wait 2000"; } > "$T/s.txt"
DS_DATA="$T/data" DS_SIZE=1280x800 DS_SCRIPT="$T/s.txt" DS_UPDATE="file://$T/latest.txt" "$I/Contents/MacOS/Drawslop" > "$O/update.txt" 2>&1 & X=$!
i=0; while kill -0 $X 2>/dev/null; do sleep 1; i=$((i+1)); [ $i -lt 90 ] || { echo "it does not close"; tail -20 "$O/update.txt"; exit 1; }; done
i=0; while [ "$(is)" != 0.1.2 ] || ! pgrep -f "$I/Contents/MacOS/Drawslop" > /dev/null; do sleep 1; i=$((i+1)); [ $i -lt 40 ] || { echo "after the update: version $(is), running: $(pgrep -f "$I/Contents/MacOS/Drawslop" || echo no)"; ls "$T/Applications"; tail -20 "$O/update.txt"; exit 1; }; done
codesign --verify --strict "$I"; [ "$(ls "$T/Applications")" = Drawslop.app ] || { ls "$T/Applications"; echo "something was left behind"; exit 1; }
echo "updated itself from 0.1.1 to $(is) and started again"
