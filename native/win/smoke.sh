#!/bin/sh
# smoke.sh PROGRAM FOLDER : in Git's shell on Windows, without a window: draws with six brushes, takes a picture (FOLDER/drawn.png) and exports a PNG, an SVG and a drawing. Fails when one is missing or empty.
# PROGRAM must have "-test" in its name: only such a copy listens to scripts.
set -eu
P=$(realpath "$1"); mkdir -p "$2"; O=$(cygpath -m "$(realpath "$2")"); T=$(cygpath -m "$(mktemp -d)"); trap 'rm -rf "$T"' EXIT
rm -f "$O"/drawn.png "$O"/out.*
tap() { printf '10 0 1 0 %s %s 0\n1 0 1 0 %s %s 0.5\n3 0 1 0 %s %s 0.5\nwait 700\n' "$1" "$2" "$1" "$2" "$1" "$2"; }
line() { awk -v y="$1" 'BEGIN{n=60;print "1 1 1 0 300 " y " 0.1";for(i=1;i<n;i++)printf "2 1 1 0 %.1f %.1f %.3f\n",300+700*i/n,y+24*sin(i/6),.15+.8*sin(3.14*i/n);print "3 1 1 0 1000 " y " 0\nwait 500"}'; }
{ y=130; for c in 323 367 411 455 587 675; do tap 410 26; tap 200 $c; tap 500 175; line $y; y=$((y+110)); done; echo "wait 2500"; echo "snap $O/drawn.png"; } > "$T/draw.txt"
run() { DS_DATA="$T/data" DS_SIZE=1280x800x1 DS_SCRIPT="$1" DS_DIALOG="${2:-}" timeout 300 "$P" >> "$O/log.txt" 2>&1 || { tail -40 "$O/log.txt"; ls -lR "$T/data"; echo "ended wrong"; exit 1; }; }
mkdir -p "$T/data"; run "$T/draw.txt"
for f in "png 894 129 441" "svg 1140 129 418" "slop 1140 179 279"; do
    set -- $f; { echo "wait 1500"; tap 1208 26; tap 1019 205; tap "$2" "$3"; echo "snap $O/$1-before.png"; tap 1017 "$4"; echo "wait 9000"; echo "snap $O/$1-after.png"; } > "$T/e.txt"; run "$T/e.txt" "$O/out.$1"
done
# Names in other scripts: two brush sets, whose letters the system's own fonts have to give. letters.png is to be looked at.
mkdir -p "$T/data/Brushes"; for n in "水彩ブラシ 한글 中文" "Кисти Łódź Ελλ"; do echo '{"presets":[{"name":"'"$n"'","group":5,"b":{}}]}' > "$T/data/Brushes/$n.slopbrush"; done
{ echo "wait 3000"; tap 410 26; echo "wait 1500"; tap 200 310; echo "wait 1000"; echo "snap $O/letters.png"; echo "wait 800"; } > "$T/l.txt"; run "$T/l.txt" ""
size() { [ "$(wc -c < "$O/$1" 2>/dev/null || echo 0)" -gt "$2" ] || { ls -l "$O"; tail -40 "$O/log.txt"; echo "$1 is missing or empty"; exit 1; }; echo "$1 $(wc -c < "$O/$1")"; }
size drawn.png 100000; size out.png 200000; size out.svg 20000; size out.slop 3000
