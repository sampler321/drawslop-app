#!/bin/sh
# smoke.sh APP FOLDER : draws in the window of the app with six brushes, exports a PNG, an SVG and a drawing, and takes pictures: drawn.png is what the app shows, screen.png the whole screen.
# ARCH=x86_64: the Intel part of it.
set -eu
P=$(cd "$1/Contents/MacOS"; pwd)/Drawslop; mkdir -p "$2"; O=$(cd "$2"; pwd); T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; rm -f "$O"/*
W=1280 H=800
# The scale of the screen: the script gives points of a 1280 wide window, the app takes pixels.
S=${SCALE:-$(osascript -l JavaScript -e 'ObjC.import("AppKit"); $.NSScreen.mainScreen.backingScaleFactor')}
echo "scale $S"
tap() { awk -v s=$S -v x="$1" -v y="$2" 'BEGIN{printf "10 0 1 0 %g %g 0\n1 0 1 0 %g %g 0.5\n3 0 1 0 %g %g 0.5\nwait 700\n",x*s,y*s,x*s,y*s,x*s,y*s}'; }
line() { awk -v s=$S -v y="$1" 'BEGIN{n=60;printf "1 1 7 0 %g %g 0.1\n",300*s,y*s;for(i=1;i<n;i++)printf "2 1 7 0 %.1f %.1f %.3f\n",(300+700*i/n)*s,(y+24*sin(i/6))*s,.15+.8*sin(3.14*i/n);printf "3 1 7 0 %g %g 0\nwait 500\n",1000*s,y*s}'; }
{ echo "wait 5000"; y=130; for c in 323 367 411 455 587 675; do tap 410 26; tap 200 $c; tap 500 175; line $y; y=$((y+110)); done; echo "wait 2500"; echo "snap $O/drawn.png"; echo "wait 1500"; } > "$T/draw.txt"
run() { DS_DATA="$T/data" DS_SIZE=${W}x$H DS_SCRIPT="$1" DS_DIALOG="${2:-}" ${ARCH:+arch -$ARCH} "$P" >> "$O/log.txt" 2>&1 & X=$!; i=0; while kill -0 $X 2>/dev/null; do sleep 1; i=$((i+1)); if [ $i = ${3:-999} ]; then screencapture -x "$O/screen.png" || true; fi; if [ $i -gt 120 ]; then sample $X 2 -file "$O/hung.txt" >/dev/null 2>&1 || true; kill -9 $X; echo "it hung"; tail -40 "$O/log.txt"; exit 1; fi; done; wait $X || { echo "ended wrong"; tail -40 "$O/log.txt"; cp ~/Library/Logs/DiagnosticReports/Drawslop* "$O/" 2>/dev/null || true; exit 1; }; }
mkdir -p "$T/data"; run "$T/draw.txt" "" 20
# Closed: the picture the next start begins with is there, whole.
L="$T/data/Previews/$(sed 's/.*"pic":"\([^"]*\)".*/\1/' "$T/data/Previews/last.json" 2>/dev/null)"; [ -f "$L" ] && [ -s "$L" ] || { ls -l "$T/data/Previews"; echo "no picture for the next start"; exit 1; }
for f in "png 894 129 441" "svg 1140 129 418" "slop 1140 179 279"; do
    set -- $f; { echo "wait 1000"; tap 1208 26; tap 1019 205; tap "$2" "$3"; tap 1017 "$4"; echo "wait 8000"; echo "snap $O/$1-after.png"; } > "$T/e.txt"; run "$T/e.txt" "$O/out.$1"
done
# Names in other scripts: two brush sets, whose letters the system's own fonts have to give. letters.png is to be looked at.
mkdir -p "$T/data/Brushes"; for n in "水彩ブラシ 한글 中文" "Кисти Łódź Ελλ"; do echo '{"presets":[{"name":"'"$n"'","group":5,"b":{}}]}' > "$T/data/Brushes/$n.slopbrush"; done
{ echo "wait 3000"; tap 410 26; echo "wait 1500"; tap 200 310; echo "wait 1000"; echo "snap $O/letters.png"; echo "wait 800"; } > "$T/l.txt"; run "$T/l.txt" ""
size() { n=$(wc -c < "$O/$1" 2>/dev/null || echo 0); [ $n -gt "$2" ] || { ls -l "$O"; tail -40 "$O/log.txt"; echo "$1 is missing or empty"; exit 1; }; echo "$1 $n"; }
cat "$T/data/graphics.txt" >> "$O/log.txt" 2>/dev/null || true
size drawn.png 60000; size out.png 200000; size out.svg 20000; size out.slop 3000
if grep -q "take the long way\|fast dabs [0-9-]" "$O/log.txt"; then grep "long way\|fast dabs" "$O/log.txt"; echo "dabs are painted the slow way"; exit 1; fi
