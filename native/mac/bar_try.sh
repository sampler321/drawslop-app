#!/bin/sh
# bar_try.sh APP FOLDER : the window by hand, on a computer nobody sits at, for it takes the mouse. Every key of the menu once and not twice, the window moved by an empty part of its bar and not by a button in it,
# a double click on the bar and back, Close, which ends the app, full screen with its other bar, and the smallest size. Pictures go to FOLDER.
set -eu
P=$(cd "$1/Contents/MacOS"; pwd)/Drawslop; mkdir -p "$2"; O=$(cd "$2"; pwd); T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; L=$O/bar.txt; bad=0
run() { mkdir -p "$T/$1"; DS_DATA="$T/$1" DS_DIALOG= DS_SIZE=$2 DS_SCRIPT="$T/$1.txt" "$P" > "$O/bar-$1.txt" 2>&1 & X=$!; i=0; while kill -0 $X 2>/dev/null; do sleep 1; i=$((i+1)); [ $i -lt 100 ] || { kill -9 $X; echo "$1: it hung"; tail -20 "$O/bar-$1.txt"; exit 1; }; done; wait $X || { echo "$1: ended wrong"; tail -30 "$O/bar-$1.txt"; exit 1; }; }
say() { echo "$1"; bad=1; }
# Save, save as, undo, redo, cut, copy, paste, duplicate, select all, group, ungroup, the whole page, open, your drawings.
{ echo "wait 2000"; while read -r k c s; do echo "real $k $c $s"; done; } > "$T/keys.txt" <<'K'
z 6 0
z 6 1
a 0 0
c 8 0
x 7 0
v 9 0
d 2 0
g 5 0
g 5 1
0 29 0
s 1 0
s 1 1
o 31 0
n 45 0
K
run keys 1000x700; grep '^REAL' "$O/bar-keys.txt"; [ "$(grep -c '^REAL.*: heard 1 times' "$O/bar-keys.txt")" = 14 ] || say "a key of the menu works more than once, or not at all"
# The bar (in the large window the tools are further right): at 402 points there is a button, between the colour and the question mark there is none (see title_bar.blood).
cat > "$T/bar.txt" <<K
wait 2500
window start
snap $O/bar-window.png
hand 825 26 885 96 1
window moved
hand 402 26 402 90 1
window button
hand 825 26 825 26 2
window large
snap $O/bar-large.png
hand 400 26 400 26 2
window back
real w 13 0
wait 9000
window STILL-THERE
K
run bar 1000x600; grep '^WINDOW\|^REAL\|^FULL' "$O/bar-bar.txt"
g() { sed -n "s/^WINDOW $1: //p" "$O/bar-bar.txt" | head -1; }
[ "$(g start | cut -d, -f1)" != "$(g moved | cut -d, -f1)" ] || say "the bar does not move the window"
[ "$(g moved | cut -d, -f1)" = "$(g button | cut -d, -f1)" ] || say "a button in the bar moves the window"
[ "$(g large | cut -d, -f1)" != "$(g button | cut -d, -f1)" ] || say "a double click on the bar does nothing"
[ "$(g back | cut -d, -f1)" = "$(g button | cut -d, -f1)" ] || say "a second double click does not bring the size back"
! grep -q STILL-THERE "$O/bar-bar.txt" || say "Close does not close"
# GitHub's machines never get done with going to full screen, not even for a program of ten lines, and until then no window leaves it or closes. So there only the way in is looked at, and on a real Mac the way back too.
cat > "$T/full.txt" <<K
wait 2500
window before
real f 3 2
wait 5000
window full
snap $O/bar-full.png
real f 3 2
wait 5000
window after
K
run full 1000x600; grep '^WINDOW\|^FULL' "$O/bar-full.txt"; h() { sed -n "s/^WINDOW $1: //p" "$O/bar-full.txt" | head -1; }
case "$(h full)" in *"full 1, own bar 0"*) ;; *) say "it is not full screen, or has the wrong bar there";; esac
if grep -q '^FULL begun' "$O/bar-full.txt"; then
    case "$(h after)" in *"full 0, own bar 1"*) ;; *) say "after full screen the window or its bar is not as before";; esac
    [ "$(h after | cut -d, -f1)" = "$(h before | cut -d, -f1)" ] || say "after full screen the window is elsewhere"
else echo "NOT TRIED: leaving full screen, as this computer never finished going there"; fi
printf 'wait 2500\nwindow small\nsnap %s\n' "$O/bar-small.png" > "$T/small.txt"; run small 600x572; grep '^WINDOW' "$O/bar-small.txt"
exit $bad
