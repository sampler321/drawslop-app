#!/bin/sh
# screens_smoke.sh PROGRAM : on a Wayland desktop without a screen: a screen at 200 %, its size changed while the mouse draws, the window taken to a second screen and back when that is unplugged.
# Every line has to be in the drawing, and the app has to paint at the size of the screen it is on. Needs sway and python3. PICS=FOLDER keeps pictures, with grim.
set -eu
P=$(realpath "$1"); T=$(mktemp -d); mkdir "$T/home" "$T/data"; mkdir -m 700 "$T/run"; X=; A=
trap 'kill $A $X 2>/dev/null || true; rm -rf "$T" 2>/dev/null || { sleep 3; rm -rf "$T" 2>/dev/null || true; }' EXIT
unset WAYLAND_DISPLAY WAYLAND_SOCKET DISPLAY DS_SCRIPT DS_X11 2>/dev/null || true
export HOME="$T/home" DS_DATA="$T/data" LIBGL_ALWAYS_SOFTWARE=1 XDG_RUNTIME_DIR="$T/run" DS_HEAR=1
printf 'output HEADLESS-1 resolution 1600x1200 position 0 0 scale 2\nworkspace 1 output HEADLESS-1\ndefault_border none\n' > "$T/sway"
WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_LIBINPUT_NO_DEVICES=1 sway -c "$T/sway" > "$T/x.txt" 2>&1 & X=$!
n=0; while ! ls "$T/run" | grep -q '^wayland-[0-9]*$'; do n=$((n+1)); [ $n -lt 100 ] || { cat "$T/x.txt"; echo "no Wayland"; exit 1; }; sleep .1; done; sleep 1
export WAYLAND_DISPLAY=$(ls "$T/run" | grep '^wayland-[0-9]*$' | head -1) SWAYSOCK=$(ls "$T"/run/sway-ipc.*.sock | head -1)
mkfifo "$T/mouse"; python3 "$(dirname "$0")/mouse_try.py" < "$T/mouse" > "$T/mouse.txt" 2>&1 & exec 3> "$T/mouse"
fail() { echo "$1"; tail -40 "$T/log.txt"; swaymsg -t get_outputs | head -40; exit 1; }
size() { n=0; while ! grep "heard 8 " "$T/log.txt" | tail -1 | grep -q "$1"; do n=$((n+1)); [ $n -lt 40 ] || fail "$2: not painted at $1"; sleep .25; done; }
pic() { [ -z "${PICS:-}" ] || { sleep 1; grim "$PICS/$1.png"; }; }
at() { echo "to $1 $2" >&3; }
down() { at $1 $2; sleep .1; echo down >&3; }
way() { i=1; while [ $i -le 8 ]; do at $(($1+($3-$1)*i/8)) $(($2+($4-$2)*i/8)); i=$((i+1)); done; }
up() { echo up >&3; sleep 1; }
: > "$T/log.txt"; "$P" > "$T/log.txt" 2>&1 & A=$!
n=0; while ! grep -q "first picture" "$T/log.txt"; do n=$((n+1)); [ $n -lt 90 ] || fail "it does not come up"; kill -0 $A 2>/dev/null || fail "it ended by itself"; sleep 1; done; sleep 3
grep -q "ready .* dpi 2.00" "$T/log.txt" || fail "a screen at 200 % is not painted for 200 %"; pic 1-twice
down 250 250; way 250 250 350 300; sleep .3; swaymsg output HEADLESS-1 scale 1 > /dev/null; size "1600.00 1200.00" "100 %"; way 700 500 900 600; up; pic 2-once
swaymsg create_output > /dev/null; sleep 1; swaymsg output HEADLESS-2 resolution 1000x900 scale 1 position 1600 0 > /dev/null; swaymsg move container to output HEADLESS-2 > /dev/null; size "1000.00 900.00" "the second screen"; sleep 1
down 2000 300; way 2000 300 2200 500; up; pic 3-second
swaymsg output HEADLESS-2 disable > /dev/null; sleep .5; swaymsg '[app_id="drawslop"] move container to workspace 1' > /dev/null 2>&1 || true; swaymsg '[app_id="drawslop"] focus' > /dev/null; size "1600.00 1200.00" "the second screen is gone"; sleep 1; down 600 300; way 600 300 800 300; up; pic 4-back
swaymsg kill > /dev/null; n=0; while kill -0 $A 2>/dev/null; do n=$((n+1)); [ $n -lt 40 ] || fail "it does not close"; sleep .5; done; A=
k=$(python3 -c "import json,sys; d=json.load(open(sys.argv[1])); print(sum(len(l['items']) for l in d['doc']['layers']))" "$T/data/autosave.slop"); [ "$k" = 3 ] || fail "$k lines in the drawing, not 3"
[ ! -f "$T/data/crashes.txt" ] || { cat "$T/data/crashes.txt"; fail "it calls that a crash"; }
echo "screens: another size while it draws, a second one, and that unplugged: all 3 lines are there"
# Logging off: told to end by the system, and a desktop that is simply gone. What was drawn a moment ago is kept both times, and neither is called a crash.
for how in TERM gone; do
    n=$(grep -c "first picture" "$T/log.txt"); "$P" >> "$T/log.txt" 2>&1 & A=$!
    i=0; while [ "$(grep -c "first picture" "$T/log.txt")" = "$n" ]; do i=$((i+1)); [ $i -lt 90 ] || fail "$how: it does not come up again"; sleep .5; done; sleep 3
    down 600 600; way 600 600 800 700; up; if [ $how = TERM ]; then kill $A; else swaymsg exit > /dev/null 2>&1 || true; fi
    i=0; while kill -0 $A 2>/dev/null; do i=$((i+1)); [ $i -lt 40 ] || { tail -20 "$T/log.txt"; echo "$how: it goes on without a desktop"; exit 1; }; sleep .5; done; A=
    k=$((k+1)); q=$(python3 -c "import json,sys; d=json.load(open(sys.argv[1])); print(sum(len(l['items']) for l in d['doc']['layers']))" "$T/data/autosave.slop"); [ "$q" = $k ] || { tail -20 "$T/log.txt"; echo "$how: $q lines are kept, not $k"; exit 1; }
    [ ! -f "$T/data/crashes.txt" ] || { cat "$T/data/crashes.txt"; echo "$how: it calls that a crash"; exit 1; }
done
echo "logging off: every line is kept"
