#!/bin/sh
# smoke.sh PROGRAM FOLDER : without a window: draws with six brushes, takes a picture (FOLDER/drawn.png) and exports a PNG, an SVG and a drawing. Fails when one is missing or empty.
set -eu
P=$(realpath "$1"); mkdir -p "$2"; O=$(realpath "$2"); T=$(mktemp -d); trap 'rm -rf "$T" 2>/dev/null || { sleep 3; rm -rf "$T" 2>/dev/null || true; }' EXIT
rm -f "$O"/drawn.png "$O"/out.*
tap() { printf '10 0 1 0 %s %s 0\n1 0 1 0 %s %s 0.5\n3 0 1 0 %s %s 0.5\nwait 700\n' "$1" "$2" "$1" "$2" "$1" "$2"; }
press() { printf '99 0 0 0 0 0 0 %s\nwait 700\n' "$1"; } # a button by its number in the app, wherever it is
line() { awk -v y="$1" 'BEGIN{n=60;print "1 1 1 0 300 " y " 0.1";for(i=1;i<n;i++)printf "2 1 1 0 %.1f %.1f %.3f\n",300+700*i/n,y+24*sin(i/6),.15+.8*sin(3.14*i/n);print "3 1 1 0 1000 " y " 0\nwait 500"}'; }
{ y=130; for c in 323 367 411 455 587 675; do tap 387 26; tap 200 $c; tap 500 175; line $y; y=$((y+110)); done; echo "wait 2500"; echo "snap $O/drawn.png"; } > "$T/draw.txt"
run() { HOME="$T/home" DS_DATA="$T/data" DS_SIZE=1280x800x1 DS_SCRIPT="$1" DS_DIALOG="${2:-}" timeout 300 "$P" > "$O/log.txt" 2>&1 || { cat "$O/log.txt"; echo "ended wrong"; exit 1; }; }
mkdir -p "$T/home" "$T/data"; run "$T/draw.txt"
# Closed: the picture the next start begins with is there, whole.
L="$T/data/Previews/$(sed 's/.*"pic":"\([^"]*\)".*/\1/' "$T/data/Previews/last.json" 2>/dev/null)"; [ -f "$L" ] && [ -s "$L" ] || { ls -l "$T/data/Previews"; echo "no picture for the next start"; exit 1; }
for f in "png 894 129 441" "psd 1064 179 441" "svg 1140 129 418" "slop 1140 179 279"; do
    set -- $f; { echo "wait 1500"; press 5; press 605; tap "$2" "$3"; tap 1017 "$4"; echo "wait 9000"; } > "$T/e.txt"; run "$T/e.txt" "$O/out.$1"
done
# Names in other scripts: two brush sets, whose letters the system's own fonts have to give. letters.png is to be looked at.
mkdir -p "$T/data/Brushes"; for n in "水彩ブラシ 한글 中文" "Кисти Łódź Ελλ"; do echo '{"presets":[{"name":"'"$n"'","group":5,"b":{}}]}' > "$T/data/Brushes/$n.slopbrush"; done
{ echo "wait 3000"; tap 387 26; echo "wait 1500"; tap 200 310; echo "wait 1000"; echo "snap $O/letters.png"; echo "wait 800"; } > "$T/l.txt"; run "$T/l.txt" ""
size() { [ "$(wc -c < "$O/$1" 2>/dev/null || echo 0)" -gt "$2" ] || { ls -l "$O"; cat "$O/log.txt"; echo "$1 is missing or empty"; exit 1; }; echo "$1 $(wc -c < "$O/$1")"; }
size drawn.png 100000; size out.png 300000; size out.psd 300000; size out.svg 20000; size out.slop 3000
