#!/bin/sh
# x11_smoke.sh PROGRAM : on an X11 desktop without a screen: draws a line with the mouse, takes it back and puts it there again with the keys, closes the window, and looks whether the drawing was kept.
# Needs xvfb, openbox and xdotool.
set -eu
P=$(realpath "$1"); T=$(mktemp -d); mkdir "$T/home" "$T/data"; X=; O=; A=
trap 'kill $A $O $X 2>/dev/null || true; rm -rf "$T" 2>/dev/null || { sleep 3; rm -rf "$T" 2>/dev/null || true; }' EXIT
unset WAYLAND_DISPLAY WAYLAND_SOCKET DS_SCRIPT 2>/dev/null || true
Xvfb -displayfd 3 -screen 0 1400x900x24 3> "$T/no" > "$T/x.txt" 2>&1 & X=$!
n=0; while [ ! -s "$T/no" ]; do n=$((n+1)); [ $n -lt 100 ] || { cat "$T/x.txt"; echo "no X server"; exit 1; }; sleep .1; done
export DISPLAY=":$(cat "$T/no")" HOME="$T/home" DS_DATA="$T/data" DS_X11=1
openbox > /dev/null 2>&1 & O=$!; sleep 1
"$P" > "$T/log.txt" 2>&1 & A=$!
fail() { echo "$1"; cat "$T/log.txt"; exit 1; }
n=0; while ! grep -q "first picture" "$T/log.txt"; do n=$((n+1)); [ $n -lt 90 ] || fail "it does not come up"; kill -0 $A 2>/dev/null || fail "it ended by itself"; sleep 1; done; sleep 3
xdotool mousemove 500 400 mousedown 1; i=0; while [ $i -lt 40 ]; do xdotool mousemove $((500+i*10)) $((400+(i%10)*12)); i=$((i+1)); done; xdotool mouseup 1; sleep 2
xdotool key ctrl+z; sleep 1; xdotool key ctrl+shift+z; sleep 1; xdotool key alt+F4
n=0; while kill -0 $A 2>/dev/null; do n=$((n+1)); [ $n -lt 40 ] || fail "it does not close"; sleep .5; done; A=
k=$(grep -o '"smooth":' "$T/data/autosave.slop" | wc -l)
[ "$k" -gt 5 ] || fail "the line is not in the drawing ($k points)"
[ ! -f "$T/data/crashes.txt" ] || { cat "$T/data/crashes.txt"; fail "it was closed as it should be, and calls that a crash"; }
echo "X11: drew a line of $k points, closed and kept it"
