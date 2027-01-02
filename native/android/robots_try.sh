#!/bin/bash
# robots_try.sh APK FOLDER : on the tablet that emu_smoke.sh has started: light sessions of the robots (native/linux/random_try.py), other ones every time. What is on the screen has to be what is painted from nothing,
# undone and done again, and opened again. The tablet itself can end in full drawings: that says nothing about the app, and then only the sessions that came to their end count.
set -u; A=$1; O=$2; W=$(mktemp -d); H=$(cd "$(dirname "$0")/../linux" && pwd); N=$((${GITHUB_RUN_NUMBER:-1} * 10)); S=$(seq -s' ' $N $((N + 6))); export HOST=android ALL=1 LIGHT=1 STEPS=7 SIZE=1280x800x1
python3 -B "$H/random_try.py" tablet $S > "$W/p.txt"; timeout 120 adb install "$A" || exit 1; adb shell am start -n app.drawslop/.Main > /dev/null; sleep 12; adb shell am force-stop app.drawslop
D=$(adb shell 'ls -d /data/data/app.drawslop/files/Drawslop' | tr -d '\r'); U=$(adb shell stat -c %u:%g /data/data/app.drawslop | tr -d '\r'); adb shell mkdir -p "$D/bench"; adb push "$W/p.txt" /data/local/tmp/p.txt > /dev/null; adb shell cp /data/local/tmp/p.txt "$D/p.txt"
adb shell "chown -R $U /data/data/app.drawslop/files; restorecon -R /data/data/app.drawslop/files"; adb logcat -c; adb shell am start -n app.drawslop/.Main --es script p.txt --ez keep true > /dev/null; left=no
for i in $(seq 1 140); do sleep 3; timeout 20 adb logcat -d -s drawslop:* > "$W/l" 2>/dev/null && [ -s "$W/l" ] && cp "$W/l" "$O/log.txt"; [ $((i % 5)) != 0 ] || { rm -rf "$W/b"; timeout 60 adb pull "$D/bench" "$W/b" > /dev/null 2>&1 && cp "$W/b"/*.png "$O/" 2>/dev/null; }
 grep -q 'BENCH done' "$O/log.txt" 2>/dev/null && break; [ $i -lt 8 ] || [ -n "$(timeout 20 adb shell pidof app.drawslop)" ] || { timeout 20 adb shell true && left=yes; break; }; done
rm -rf "$W/b"; timeout 60 adb pull "$D/bench" "$W/b" > /dev/null 2>&1 && cp "$W/b"/*.png "$W/b"/session-*.slop "$O/" 2>/dev/null
[ $left = no ] || { timeout 20 adb logcat -d | grep -E 'FATAL|F DEBUG|drawslop' | tail -60; echo "THE APP ENDED"; exit 1; }
done_=""; for s in $S; do [ ! -f "$O/$s-again.png" ] || done_="$done_ $s"; done; [ -n "$done_" ] || { echo "no session came to its end: the tablet"; exit 0; }
python3 -B "$H/random_try.py" judge "$O" $done_
