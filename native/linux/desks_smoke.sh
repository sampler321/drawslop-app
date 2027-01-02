#!/bin/sh
# desks_smoke.sh PROGRAM [sway|kwin|mutter ...] : the app on real desktops without a screen: an ordinary one, a laptop with little room, and one at 300 %. Its window has to fit, ask for a bar with a cross,
# not be cut off by the desktop, and close when it is told to. Not as root. Without names: each of the three that is installed, and at least one.
# Then a start without graphics that are good enough: it goes on with the processor, and says so in a window when that can not do it either. And files given to it while it runs.
set -eu
P=$(realpath "$1"); shift; W=$(mktemp -d); trap 'rm -rf "$W"' EXIT; export LIBGL_ALWAYS_SOFTWARE=1
unset WAYLAND_DISPLAY WAYLAND_SOCKET DISPLAY DS_SCRIPT DS_X11 2>/dev/null || true
V="$*"; [ -n "$V" ] || for d in sway:sway kwin_wayland:kwin mutter:mutter; do command -v "${d%:*}" > /dev/null && V="$V ${d#*:}"; done; [ -n "$V" ] || { echo "no desktop to try"; exit 1; }
# try DESKTOP WIDTH HEIGHT SCALE, in dots
try() { N="$1-$2x$3-$4"; T="$W/$N"; mkdir -p "$T/drawslop"; mkdir -m 700 "$T/run"; X=; A=; export HOME="$T" XDG_RUNTIME_DIR="$T/run" DS_DATA="$T/drawslop"
  fail() { echo "$N: $1" > "$T/wrong"; { tail -5 "$T/desk.txt"; grep -v '[#@][0-9]*\.' "$T/log.txt" | tail -15; grep 'configure\|set_min_size\|error' "$T/log.txt" | tail -12; } >> "$T/wrong" 2>/dev/null || true; kill $A $X 2>/dev/null || true; exit 1; }
  case $1 in
    sway) printf 'output HEADLESS-1 resolution %sx%s position 0 0 scale %s\nfor_window [app_id="drawslop"] floating enable\n' $2 $3 $4 > "$T/c"; WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_LIBINPUT_NO_DEVICES=1 sway -c "$T/c" > "$T/desk.txt" 2>&1 & X=$!;;
    kwin) dbus-run-session -- kwin_wayland --virtual --width $(($2/$4)) --height $(($3/$4)) --scale $4 --no-lockscreen --socket wayland-9 > "$T/desk.txt" 2>&1 & X=$!;;
    mutter) dbus-run-session -- mutter --headless --wayland --no-x11 --virtual-monitor $2x$3 --wayland-display wayland-9 > "$T/desk.txt" 2>&1 & X=$!;;
  esac
  n=0; while ! ls "$T/run" | grep -q '^wayland-[0-9]*$'; do n=$((n+1)); [ $n -lt 150 ] || fail "the desktop does not start"; sleep .1; done; sleep 2
  export WAYLAND_DISPLAY=$(ls "$T/run" | grep '^wayland-[0-9]*$' | head -1)
  WAYLAND_DEBUG=1 "$P" > "$T/log.txt" 2>&1 & A=$!
  n=0; while ! grep -q "first picture" "$T/log.txt"; do n=$((n+1)); [ $n -lt 120 ] || fail "it does not come up"; kill -0 $A 2>/dev/null || fail "it ended by itself"; sleep .5; done; sleep 3
  kill -0 $A 2>/dev/null || fail "the desktop cut it off"
  s=$(grep -o 'ready [0-9]*x[0-9]*' "$T/log.txt" | head -1); w=${s#ready }; h=${w#*x}; w=${w%x*}
  [ "$w" -le $2 ] && [ "$h" -le $3 ] || fail "a window of $w by $h dots on a screen of $2 by $3"
  # The least it may be has to fit as well, or it can not be made any smaller: in the room the desktop says there is, or else in the screen that was asked for (the newest KWin takes its size another way).
  m=$(grep -o 'set_min_size([0-9]*, [0-9]*)' "$T/log.txt" | tail -1 | tr -dc '0-9 '); r=$(grep -o 'configure_bounds([0-9]*, [0-9]*)' "$T/log.txt" | tail -1 | tr -dc '0-9 ')
  awk -v m="$m" -v r="$r" -v w=$2 -v h=$3 -v k=$4 'BEGIN{split(m,q," ");if(split(r,b," ")==2&&b[1]>0&&b[2]>0)exit !(q[1]>0&&q[1]<=b[1]+1&&q[2]<=b[2]+1);exit !(q[1]>0&&q[1]*k<=w+k&&q[2]*k<=h+k)}' || fail "the least size is $m points, on $2 by $3 dots at $4"
  if grep -q 'zxdg_decoration_manager_v1' "$T/log.txt"; then grep -q 'toplevel_decoration_v1.*set_mode(2)' "$T/log.txt" || fail "no bar above the window"; b=", with a bar"; else b=", no bar on this desktop"; fi
  kill $A; n=0; while kill -0 $A 2>/dev/null; do n=$((n+1)); [ $n -lt 40 ] || fail "it does not close"; sleep .5; done
  [ ! -f "$T/drawslop/crashes.txt" ] || fail "it calls that a crash"; kill $X 2>/dev/null || true; echo "$N: ${w}x$h$b"; }
for d in $V; do ( try $d 1400 900 1 ) & if [ $d = mutter ]; then ( try $d 960 540 1 ) & else ( try $d 1920 1080 2 ) & ( try $d 2400 1800 3 ) & fi; done; wait
cat "$W"/*/wrong 2>/dev/null && exit 1

command -v Xvfb > /dev/null || { echo "no Xvfb: the rest is left out"; exit 0; }
T="$W/x"; mkdir -p "$T/drawslop" "$T/bin" "$T/my files"; export HOME="$T" DS_DATA="$T/drawslop" DS_X11=1 PATH="$T/bin:$PATH"; unset WAYLAND_DISPLAY XDG_RUNTIME_DIR
Xvfb -displayfd 3 -screen 0 1400x900x24 3> "$T/no" > /dev/null 2>&1 & X=$!; A=; trap 'kill $A $X 2>/dev/null || true; rm -rf "$W"' EXIT
n=0; while [ ! -s "$T/no" ]; do n=$((n+1)); [ $n -lt 100 ] || { echo "no X server"; exit 1; }; sleep .1; done; export DISPLAY=":$(cat "$T/no")"
bad() { echo "$1"; tail -20 "$T/log.txt"; exit 1; }
printf '#!/bin/sh\nfor a; do echo "$a"; done >> "%s/told"\n' "$T" > "$T/bin/zenity"; chmod 755 "$T/bin/zenity"
DS_SOFT=1 MESA_GLES_VERSION_OVERRIDE=3.1 timeout 30 "$P" > "$T/log.txt" 2>&1 && bad "it says that all went well without graphics"
grep -q "graphics driver" "$T/told" || bad "without graphics it ends and says nothing"
MESA_GLES_VERSION_OVERRIDE=3.1 "$P" > "$T/log.txt" 2>&1 & A=$!
n=0; while ! grep -q "first picture" "$T/log.txt"; do n=$((n+1)); [ $n -lt 120 ] || bad "it does not go on with the processor"; kill -0 $A 2>/dev/null || bad "it ended, and did not go on with the processor"; sleep .5; done; sleep 2
echo "without good graphics: goes on with the processor, and tells it when that is no use either"
# As a file manager does it: the app is started again with a file, and the one that is open takes it.
echo '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 90 60"><rect x="5" y="5" width="40" height="30" fill="#12ab34"/><circle cx="60" cy="40" r="15" fill="#b01030"/></svg>' > "$T/my files/Zeichnung für Łódź 100%.SVG"
timeout 60 "$P" "$T/my files/Zeichnung für Łódź 100%.SVG" > "$T/two.txt" 2>&1 || bad "the second start ends wrong"
k=0; n=0; while [ "$k" != 2 ]; do n=$((n+1)); [ $n -lt 60 ] || bad "the file that was opened from outside is not there: $k shapes"; sleep .5; k=$(python3 -c "import json,sys; d=json.load(open(sys.argv[1])); print(sum(len(l['items']) for l in d['doc']['layers']))" "$T/drawslop/autosave.slop" 2>/dev/null || echo 0); done
kill $A; n=0; while kill -0 $A 2>/dev/null; do n=$((n+1)); [ $n -lt 40 ] || bad "it does not close"; sleep .5; done; A=; echo "a file from outside: taken by the app that is open"
