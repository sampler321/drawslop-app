#!/bin/sh
# smoke.sh PROGRAM FOLDER : in Git's shell on Windows, without a window: draws with six brushes, takes a picture (FOLDER/drawn.png) and exports a PNG, an SVG and a drawing. Fails when one is missing or empty.
# PROGRAM must have "-test" in its name: only such a copy listens to scripts.
set -eu
P=$(realpath "$1"); mkdir -p "$2"; O=$(cygpath -m "$(realpath "$2")"); T=$(cygpath -m "$(mktemp -d)"); trap 'rm -rf "$T"' EXIT
rm -f "$O"/drawn.png "$O"/out.*
tap() { printf '10 0 1 0 %s %s 0\n1 0 1 0 %s %s 0.5\n3 0 1 0 %s %s 0.5\nwait 700\n' "$1" "$2" "$1" "$2" "$1" "$2"; }
press() { printf '99 0 0 0 0 0 0 %s\nwait 700\n' "$1"; } # a button by its number in the app, wherever it is
line() { awk -v y="$1" 'BEGIN{n=60;print "1 1 1 0 300 " y " 0.1";for(i=1;i<n;i++)printf "2 1 1 0 %.1f %.1f %.3f\n",300+700*i/n,y+24*sin(i/6),.15+.8*sin(3.14*i/n);print "3 1 1 0 1000 " y " 0\nwait 500"}'; }
{ y=130; for c in 323 367 411 455 587 675; do tap 387 26; tap 200 $c; tap 500 175; line $y; y=$((y+110)); done; echo "wait 2500"; echo "snap $O/drawn.png"; } > "$T/draw.txt"
run() { DS_DATA="$T/data" DS_SIZE=1280x800x1 DS_SCRIPT="$1" DS_DIALOG="${2:-}" timeout 300 "$P" >> "$O/log.txt" 2>&1 || { tail -40 "$O/log.txt"; ls -lR "$T/data"; echo "ended wrong"; exit 1; }; }
mkdir -p "$T/data"; run "$T/draw.txt"
for f in "png 894 129 441" "psd 1064 179 441" "svg 1140 129 418" "slop 1140 179 279"; do
    set -- $f; { echo "wait 1500"; press 5; press 605; tap "$2" "$3"; echo "snap $O/$1-before.png"; tap 1017 "$4"; echo "wait 9000"; echo "snap $O/$1-after.png"; } > "$T/e.txt"; run "$T/e.txt" "$O/out.$1"
done
# Names in other scripts: two brush sets, whose letters the system's own fonts have to give. letters.png is to be looked at.
mkdir -p "$T/data/Brushes"; for n in "水彩ブラシ 한글 中文" "Кисти Łódź Ελλ"; do echo '{"presets":[{"name":"'"$n"'","group":5,"b":{}}]}' > "$T/data/Brushes/$n.slopbrush"; done
{ echo "wait 3000"; tap 387 26; echo "wait 1500"; tap 200 310; echo "wait 1000"; echo "snap $O/letters.png"; echo "wait 800"; } > "$T/l.txt"; run "$T/l.txt" ""
size() { [ "$(wc -c < "$O/$1" 2>/dev/null || echo 0)" -gt "$2" ] || { ls -l "$O"; tail -40 "$O/log.txt"; echo "$1 is missing or empty"; exit 1; }; echo "$1 $(wc -c < "$O/$1")"; }
# An SVG that another program copied is pasted as shapes, and a picture copied here is on the clipboard.
echo '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 90 60"><rect x="5" y="5" width="40" height="30" fill="#12ab34"/><circle cx="60" cy="40" r="15" fill="#b01030"/></svg>' > "$T/a.svg"; powershell -NoProfile -Command "Set-Clipboard -Value (Get-Content -Raw '$T/a.svg')"
printf "wait 4000\n5 0 0 8 0 0 0 86\n6 0 0 8 0 0 0 86\nwait 3000\n5 0 0 24 0 0 0 67\n6 0 0 24 0 0 0 67\nwait 5000\n" > "$T/c.txt"; (T="$T/two"; mkdir -p "$T/data"; export DS_CLIP=1; cp "$T/../c.txt" "$T/"; run "$T/c.txt"); n=$(grep -o '"fill":true' "$T/two/data/autosave.slop" | wc -l); [ "$n" = 2 ] || { tail -20 "$O/log.txt"; echo "pasted $n shapes, not 2"; exit 1; }
powershell -NoProfile -STA -Command "Add-Type -A System.Windows.Forms; \$i=[Windows.Forms.Clipboard]::GetImage(); if(!\$i){[Windows.Forms.Clipboard]::GetDataObject().GetFormats(); exit 1}; 'clipboard: a picture of '+\$i.Width+' x '+\$i.Height" || { echo "no picture on the clipboard"; exit 1; }
size drawn.png 100000; size out.png 200000; size out.psd 300000; size out.svg 20000; size out.slop 3000
