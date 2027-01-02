#!/bin/sh
# sim_smoke.sh APP FOLDER : starts the app in an iPad simulator, draws a few strokes with the pen and takes pictures: drawn.png, and again.png after it was closed and opened again.
set -eu
A=$1; mkdir -p "$2"; O=$(cd "$2"; pwd); rm -f "$O"/*
D=$(xcrun simctl list devices available -j | python3 -c 'import json,sys
v=[(k,d) for k,l in json.load(sys.stdin)["devices"].items() for d in l if "iPad" in d["name"]]
v.sort(key=lambda x:("Pro 11" in x[1]["name"],x[0]));print(v[-1][1]["udid"]);print(v[-1],file=sys.stderr)')
xcrun simctl boot "$D"; xcrun simctl bootstatus "$D" -b >/dev/null; trap 'xcrun simctl shutdown "$D" || true' EXIT
xcrun simctl install "$D" "$A"; ID=$(plutil -extract CFBundleIdentifier raw "$A/Info.plist"); H=$(xcrun simctl get_app_container "$D" "$ID" data); mkdir -p "$H/Documents"
awk 'BEGIN{n=90;for(k=0;k<4;k++){y=900+k*260;printf "1 1 7 0 500 %d 0.1\n",y;for(i=1;i<n;i++)printf "2 1 7 0 %.1f %.1f %.3f\n",500+1200*i/n,y+70*sin(i/8),.15+.8*sin(3.14*i/n);printf "3 1 7 0 1700 %d 0\nwait 500\n",y}print "wait 1500\nstat strokes"}' > "$H/Documents/draw.txt"; echo "stat opened" > "$H/Documents/look.txt"
go() { SIMCTL_CHILD_DS_SCRIPT=$1 SIMCTL_CHILD_DS_KEEP=1 xcrun simctl launch --terminate-running-process --stdout="$O/$2.log" --stderr="$O/$2.err" "$D" "$ID"; i=0; until grep -q 'BENCH done' "$O/$2.log" 2>/dev/null; do sleep 1; i=$((i+1)); [ $i -lt 120 ] || { tail -20 "$O/$2.log" "$O/$2.err"; echo "it did not get through the script"; exit 1; }; done; sleep 6; xcrun simctl io "$D" screenshot "$O/$2.png"; }
go draw.txt drawn
S=$(wc -c < "$H/Documents/bench/autosave.slop" 2>/dev/null || echo 0); echo "kept drawing: $((S)) bytes"; [ $((S)) -gt 1500 ] || { ls -lR "$H/Documents"; echo "the drawing was not kept"; exit 1; }
xcrun simctl terminate "$D" "$ID" || true; go look.txt again
# Names in other scripts, with the iPad's own fonts: letters.png is to be looked at. The brush is tapped, which opens the list.
xcrun simctl terminate "$D" "$ID" || true; mkdir -p "$H/Documents/bench/Brushes"; for n in "水彩ブラシ 한글 中文" "Кисти Łódź Ελλ"; do echo '{"presets":[{"name":"'"$n"'","group":5,"b":{}}]}' > "$H/Documents/bench/Brushes/$n.slopbrush"; done
printf 'wait 2500\n1 1 7 0 496 68 0.5\nwait 60\n3 1 7 0 496 68 0\nwait 2500\n' > "$H/Documents/letters.txt"; go letters.txt letters
# The hands: a leaning pen, a resting hand that must leave no mark, two fingers that undo, three that redo, a double tap and a squeeze of the Pencil. hands.png is to be looked at.
xcrun simctl terminate "$D" "$ID" || true
awk 'function pen(y,tx,ty, i){printf "1 1 7 0 500 %d .1 0 %d %d\n",y,tx,ty;for(i=1;i<60;i++)printf "2 1 7 0 %d %d %.2f 0 %d %d\n",500+i*20,y,.2+i/90,tx,ty;printf "3 1 7 0 1700 %d 0\nwait 400\n",y}
function tap(n, k){for(k=0;k<n;k++)printf "1 2 %d 0 %d 1500 .5\n",20+k,700+k*160;print "wait 60";for(k=0;k<n;k++)printf "3 2 %d 0 %d 1500 .5\n",20+k,700+k*160;print "wait 900"}
BEGIN{print "wait 2000";pen(700,0,0);pen(850,55,0);print "1 2 40 0 1500 1400 .5\n1 2 41 0 1600 1450 .5\nwait 200";pen(1000,0,-60);print "3 2 40 0 1501 1401 .5\n3 2 41 0 1601 1451 .5\nwait 1700";tap(2);tap(3)
print "16 1 1 0 900 1200 0 1 0 0 1\nwait 500\n16 1 1 0 900 1200 0 1 0 0 1\nwait 500\n16 1 1 0 900 1200 0 2 0 0 5\nwait 600\n16 1 1 0 900 1200 0 3 0 0 5\nwait 600\nstat hands"}' > "$H/Documents/hands.txt"; go hands.txt hands
cat "$O"/*.log | grep BENCH
# Letters that take more than one key, as the system hands them over: put together, chosen, one that takes the place of the last, an emoji, and Korean that is still unfinished. type.png is to be looked at.
xcrun simctl terminate "$D" "$ID" || true; rm -f "$H/Documents/bench/autosave.slop"
printf '%s\n' 'wait 2000' '99 0 0 0 0 0 0 17' 'wait 500' '99 0 0 0 0 0 0 17' 'wait 500' '99 0 0 0 0 0 0 4888' 'wait 3000' 'mark か' 'mark かんじ' 'mark 漢字' 'put 漢字' 'put e' 'swap é' 'put 😀' 'wait 500' 'mark 한' 'wait 1500' > "$H/Documents/type.txt"; go type.txt type
grep 'BENCH letters\|nobody types' "$O/type.log"; xcrun simctl terminate "$D" "$ID" || true; grep -q '漢字é😀' "$H/Documents/bench/autosave.slop" || { echo "the letters did not get into the text"; exit 1; }
