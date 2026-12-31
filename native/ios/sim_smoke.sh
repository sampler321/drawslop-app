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
cat "$O"/*.log | grep BENCH
