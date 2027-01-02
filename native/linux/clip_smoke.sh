#!/bin/sh
# clip_smoke.sh PROGRAM x11|wayland : copies an SVG in one program and pastes it here, copies a picture here and pastes it in another, on a desktop without a screen.
# Needs python3, and xvfb, openbox, xdotool, xclip or sway, wtype, wl-clipboard.
set -eu
P=$(realpath "$1"); M=$2; T=$(mktemp -d); mkdir "$T/home" "$T/data"; X=; O=; A=
trap 'kill $A $O $X 2>/dev/null || true; rm -rf "$T" 2>/dev/null || { sleep 3; rm -rf "$T" 2>/dev/null || true; }' EXIT
unset WAYLAND_DISPLAY WAYLAND_SOCKET DISPLAY DS_SCRIPT 2>/dev/null || true
export HOME="$T/home" DS_DATA="$T/data" LIBGL_ALWAYS_SOFTWARE=1
echo '<?xml version="1.0"?><svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 90 60"><rect x="5" y="5" width="40" height="30" fill="#12ab34"/><circle cx="60" cy="40" r="15" fill="#b01030"/></svg>' > "$T/a.svg"
if [ "$M" = x11 ]; then
    export DS_X11=1
    Xvfb -displayfd 3 -screen 0 1400x900x24 3> "$T/no" > "$T/x.txt" 2>&1 & X=$!
    n=0; while [ ! -s "$T/no" ]; do n=$((n+1)); [ $n -lt 100 ] || { echo "no X server"; exit 1; }; sleep .1; done
    export DISPLAY=":$(cat "$T/no")"; openbox > /dev/null 2>&1 & O=$!; sleep 1
    give() { xclip -selection clipboard -t "$1" -i "$2"; }; take() { timeout 10 xclip -selection clipboard -t "$1" -o; }; key() { xdotool key "$1"; }
else
    export XDG_RUNTIME_DIR="$T/run"; mkdir -m 700 "$T/run"; printf 'output HEADLESS-1 resolution 1400x900\n' > "$T/sway"
    WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_LIBINPUT_NO_DEVICES=1 sway -c "$T/sway" > "$T/x.txt" 2>&1 & X=$!
    n=0; while ! ls "$T/run" | grep -q '^wayland-[0-9]*$'; do n=$((n+1)); [ $n -lt 100 ] || { cat "$T/x.txt"; echo "no Wayland"; exit 1; }; sleep .1; done
    export WAYLAND_DISPLAY=$(ls "$T/run" | grep '^wayland-[0-9]*$' | head -1)
    give() { wl-copy -t "$1" < "$2"; }; take() { timeout 10 wl-paste -t "$1"; }
    key() { case $1 in ctrl+v) wtype -s 600 -M ctrl v;; ctrl+c) wtype -s 600 -M ctrl c;; ctrl+a) wtype -s 600 -M ctrl a;; ctrl+shift+c) wtype -s 600 -M ctrl -M shift c;; esac; }
fi
fail() { echo "$M: $1"; cat "$T/log.txt"; exit 1; }
count() { python3 -c "import json,sys; d=json.load(open(sys.argv[1])); print(sum(len(l['items']) for l in d['doc']['layers']))" "$T/data/autosave.slop" 2>/dev/null || echo none; }
waits() { n=0; while [ "$(count)" != "$1" ]; do n=$((n+1)); [ $n -lt 60 ] || fail "$2: $(count) shapes, not $1"; sleep .5; done; }
"$P" > "$T/log.txt" 2>&1 & A=$!
n=0; while ! grep -q "first picture" "$T/log.txt"; do n=$((n+1)); [ $n -lt 90 ] || fail "it does not come up"; kill -0 $A 2>/dev/null || fail "it ended by itself"; sleep 1; done; sleep 3
give image/svg+xml "$T/a.svg"; sleep 1; key ctrl+v; waits 2 "an SVG"
give "$([ "$M" = x11 ] && echo UTF8_STRING || echo 'text/plain;charset=utf-8')" "$T/a.svg"; sleep 1; key ctrl+v; waits 4 "an SVG as words"
# Copied here after that: one of its own shapes comes, not the SVG again.
key ctrl+a; sleep 1; key ctrl+c; sleep 3; key ctrl+v; waits 8 "its own shapes"
key ctrl+shift+c; sleep 4; take image/png > "$T/out.png" || fail "no picture"
python3 - "$T/out.png" <<'Y' || fail "that is no good picture"
import sys,struct,zlib
b=open(sys.argv[1],'rb').read(); assert b[:4]==b'\x89PNG' and b[-8:-4]==b'IEND'; w,h=struct.unpack('>II',b[16:24]); print('picture',w,h,len(b)); assert w>20 and h>20
Y
# A picture becomes the photo to draw from, and is kept with the drawing.
give image/png "$T/out.png"; sleep 1; key ctrl+v; n=0; while ! ls "$T/data/Photos" 2>/dev/null | grep -q .; do n=$((n+1)); [ $n -lt 40 ] || fail "the picture is not taken"; sleep .5; done
[ -z "$(ls "$T/data/Pasted")" ] || fail "something is left in Pasted"
echo "$M: copy and paste with other programs works"
