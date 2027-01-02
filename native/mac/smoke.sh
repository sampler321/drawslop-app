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
press() { printf '99 0 0 0 0 0 0 %s\nwait 700\n' "$1"; } # a button by its number in the app, wherever it is
line() { awk -v s=$S -v y="$1" 'BEGIN{n=60;printf "1 1 7 0 %g %g 0.1\n",300*s,y*s;for(i=1;i<n;i++)printf "2 1 7 0 %.1f %.1f %.3f\n",(300+700*i/n)*s,(y+24*sin(i/6))*s,.15+.8*sin(3.14*i/n);printf "3 1 7 0 %g %g 0\nwait 500\n",1000*s,y*s}'; }
{ echo "wait 5000"; y=130; for c in 323 367 411 455 587 675; do tap 387 26; tap 200 $c; tap 500 175; line $y; y=$((y+110)); done; echo "wait 2500"; echo "snap $O/drawn.png"; echo "wait 1500"; } > "$T/draw.txt"
run() { DS_DATA="$T/data" DS_SIZE=${W}x$H DS_SCRIPT="$1" DS_DIALOG="${2:-}" ${ARCH:+arch -$ARCH} "$P" >> "$O/log.txt" 2>&1 & X=$!; i=0; while kill -0 $X 2>/dev/null; do sleep 1; i=$((i+1)); if [ $i = ${3:-999} ]; then screencapture -x "$O/screen.png" || true; fi; if [ $i -gt 120 ]; then sample $X 2 -file "$O/hung.txt" >/dev/null 2>&1 || true; kill -9 $X; echo "it hung"; tail -40 "$O/log.txt"; exit 1; fi; done; wait $X || { echo "ended wrong"; tail -40 "$O/log.txt"; cp ~/Library/Logs/DiagnosticReports/Drawslop* "$O/" 2>/dev/null || true; exit 1; }; }
mkdir -p "$T/data"; run "$T/draw.txt" "" 20
# Closed: the picture the next start begins with is there, whole.
L="$T/data/Previews/$(sed 's/.*"pic":"\([^"]*\)".*/\1/' "$T/data/Previews/last.json" 2>/dev/null)"; [ -f "$L" ] && [ -s "$L" ] || { ls -l "$T/data/Previews"; echo "no picture for the next start"; exit 1; }
for f in "png 894 129 441" "psd 1064 179 441" "svg 1140 129 418" "slop 1140 179 279"; do
    set -- $f; { echo "wait 1000"; press 5; press 605; tap "$2" "$3"; tap 1017 "$4"; echo "wait 20000"; echo "snap $O/$1-after.png"; } > "$T/e.txt"; run "$T/e.txt" "$O/out.$1"
done
# Keys pressed for real, in the menu (undo, redo, select all) and not in it (the list of keys): the app hears each of them once. They all came twice once.
printf 'wait 2000\nreal z 6 0\nreal z 6 1\nreal a 0 0\nreal k 40 0\nwait 500\n' > "$T/k.txt"; run "$T/k.txt" ""
grep "^REAL" "$O/log.txt" || true; [ "$(grep -c "^REAL.*: heard 1 times" "$O/log.txt")" = 4 ] || { echo "a key of the menu works more than once, or not at all"; exit 1; }
# Names in other scripts: two brush sets, whose letters the system's own fonts have to give. letters.png is to be looked at.
mkdir -p "$T/data/Brushes"; for n in "水彩ブラシ 한글 中文" "Кисти Łódź Ελλ"; do echo '{"presets":[{"name":"'"$n"'","group":5,"b":{}}]}' > "$T/data/Brushes/$n.slopbrush"; done
{ echo "wait 3000"; tap 387 26; echo "wait 1500"; tap 200 310; echo "wait 1000"; echo "snap $O/letters.png"; echo "wait 800"; } > "$T/l.txt"; run "$T/l.txt" ""
# An SVG that another program copied is pasted as shapes, and a picture copied here is on the clipboard.
echo '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 90 60"><rect x="5" y="5" width="40" height="30" fill="#12ab34"/><circle cx="60" cy="40" r="15" fill="#b01030"/></svg>' | pbcopy
printf "wait 4000\n5 0 0 8 0 0 0 86\n6 0 0 8 0 0 0 86\nwait 3000\n5 0 0 24 0 0 0 67\n6 0 0 24 0 0 0 67\nwait 5000\n" > "$T/c.txt"; (T="$T/two"; mkdir -p "$T/data"; export DS_CLIP=1; cp "$T/../c.txt" "$T/"; run "$T/c.txt"); n=$(grep -o '"fill":true' "$T/two/data/autosave.slop" | wc -l | tr -d ' '); [ "$n" = 2 ] || { tail -20 "$O/log.txt"; echo "pasted $n shapes, not 2"; exit 1; }
# Two files opened at once, as from the Finder: both come in, one after the other.
mkdir -p "$T/files"; for k in 1 2; do echo '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 90 60"><rect x="5" y="5" width="4'$k'" height="30" fill="#12ab34"/></svg>' > "$T/file$k.svg"; done; echo "wait 7000" > "$T/f.txt"
open -n -W -a "${P%/Contents/MacOS/Drawslop}" --env DS_DATA="$T/files" --env DS_SCRIPT="$T/f.txt" --env DS_SIZE=${W}x$H "$T/file1.svg" "$T/file2.svg" & X=$!; i=0; while kill -0 $X 2>/dev/null && [ $i -lt 90 ]; do sleep 1; i=$((i+1)); done
n=$(grep -o '"fill":true' "$T/files/autosave.slop" | wc -l | tr -d ' '); [ "$n" = 2 ] || { ls -l "$T/files"; echo "of two files opened at once $n came in"; exit 1; }
osascript -e 'clipboard info' | tee "$T/info"; grep -qi "PNG" "$T/info" || { echo "no picture on the clipboard"; exit 1; }
size() { n=$(wc -c < "$O/$1" 2>/dev/null || echo 0); [ $n -gt "$2" ] || { ls -l "$O"; tail -40 "$O/log.txt"; echo "$1 is missing or empty"; exit 1; }; echo "$1 $n"; }
cat "$T/data/graphics.txt" >> "$O/log.txt" 2>/dev/null || true
size drawn.png 60000; size out.png 200000; size out.psd 300000; size out.svg 20000; size out.slop 3000
python3 - "$O" <<'P'
import sys,struct,zlib
def read(p):
    b=open(p,'rb').read();i=8;d=b''
    while i<len(b):
        n,t=struct.unpack('>I4s',b[i:i+8]);c=b[i+8:i+8+n];i+=n+12
        if t==b'IHDR': w,h,depth,kind=struct.unpack('>IIBB',c[:10])
        if t==b'IDAT': d+=c
    k={2:3,6:4}[kind]*(depth//8);d=zlib.decompress(d);r=bytearray(w*k);o=[]
    for y in range(h):
        f=d[y*(w*k+1)];l=bytearray(d[y*(w*k+1)+1:(y+1)*(w*k+1)])
        for x in range(w*k):
            a=l[x-k] if x>=k else 0;u=r[x];c=r[x-k] if x>=k else 0;p=a+u-c
            l[x]=l[x]+(0,a,u,(a+u)//2,min((abs(p-a),0,a),(abs(p-u),1,u),(abs(p-c),2,c))[2])[f]&255
        r=l;o.append(l)
    return w,k,depth//8,o
def grey(p): # how many dots of the fourth line are neither ink nor paper
    w,k,z,o=read(p);s=w/1280;n=0
    for y in range(int(425*s),int(500*s)):
        for x in range(int(760*s),int(1000*s)): n+=60<o[y][x*k+z]<225
    return n/s
a,b=grey(sys.argv[1]+'/drawn.png'),grey(sys.argv[1]+'/letters.png');print('grey dots beside the marker: %d when drawn, %d when opened again'%(a,b))
if b>a*1.5+60: print('the marker has a rim after the drawing was opened again');sys.exit(1)
P
if grep -q "take the long way\|fast dabs [0-9-]" "$O/log.txt"; then grep "long way\|fast dabs" "$O/log.txt"; echo "dabs are painted the slow way"; exit 1; fi
