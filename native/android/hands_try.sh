#!/bin/bash
# hands_try.sh APK FOLDER : on the tablet that emu_smoke.sh has started: what happens to a line when the tablet is turned, the app is left, or the window gets another size in the middle of it; when Android
# ends the app behind another one; when a drawing is opened from outside; and with a real keyboard. Every line has to be in the drawing. Pictures go to FOLDER.
set -u; A=$1; O=$2; W=$(mktemp -d); bad=0; say() { echo "$1"; [ "$2" = ok ] || bad=1; }
timeout 120 adb install "$A" || exit 1; adb logcat -c
pid() { adb shell pidof app.drawslop | tr -d '\r'; }
snap() { adb exec-out screencap -p > "$O/$1.png"; }
open() { adb shell am start -n app.drawslop/.Main > /dev/null; }
up() { n=$(adb logcat -d | grep -c 'drawslop: first picture'); open; for i in $(seq 1 40); do [ "$(adb logcat -d | grep -c 'drawslop: first picture')" -gt "$n" ] && break; sleep 1; done; sleep 9; }
line() { adb shell input stylus swipe "$@"; }
auto() { adb shell 'ls /data/data/app.drawslop/files/Drawslop/autosave.slop /data/user/0/app.drawslop/files/Drawslop/autosave.slop 2>/dev/null' | head -1 | tr -d '\r'; }
# How many strokes the drawing has once it is saved: at once when the app is not in front any more.
lines() { adb exec-out cat "$(auto)" > "$W/a.slop"; python3 -c "import json,sys; d=json.load(open(sys.argv[1])); print(sum(len(l['items']) for l in d['doc']['layers']))" "$W/a.slop" 2>/dev/null || echo none; }
home() { adb shell input keyevent KEYCODE_HOME; sleep 4; }
is() { k=$(lines); [ "$k" = "$1" ] && say "$2: $k lines" ok || say "$2: $k lines, not $1" no; }
adb shell settings put system accelerometer_rotation 0; adb shell settings put system user_rotation 0
up; P=$(pid); [ -n "$P" ] && say "it runs" ok || { adb logcat -d | tail -60; say "it does not run" no; exit 1; }
adb shell dumpsys window | grep -q ImmersiveModeConfirmation && { adb shell input tap 1758 377; sleep 2; }
line 800 500 1600 600 600; sleep 1; home; is 1 "one line, then away"; open; sleep 5
# Turned in the middle of a line.
line 800 800 1600 900 3000 & sleep 1.3; adb shell settings put system user_rotation 1; wait $!; sleep 5; snap h1-turned
line 500 1400 1000 1500 600; sleep 1; home; is 3 "turned while it draws, and one more line upright"; open; sleep 5; snap h2-upright
# Away in the middle of a line: it stays as far as it came.
line 500 900 1100 1000 3000 & sleep 1.3; adb shell input keyevent KEYCODE_HOME; wait $!; sleep 4; is 4 "left while it draws"; open; sleep 5
adb shell settings put system user_rotation 0; sleep 5
# A window of another size, as beside another app.
line 800 1100 1600 1200 3000 & sleep 1.3; adb shell wm size 1500x1300; wait $!; sleep 6; snap h3-small; line 500 500 900 600 600; sleep 2; adb shell wm size reset; sleep 6; snap h4-large; home; is 6 "another size while it draws, and one more line in that"
[ "$(pid)" = "$P" ] && say "it was the same process all along" ok || say "the app ended: $P, now $(pid)" no
# Android ends it behind another app. That is no crash, and nothing is lost.
adb shell am kill app.drawslop; sleep 2; [ -z "$(pid)" ] && say "Android ended it" ok || say "Android did not end it" no
up; snap h5-back; home; is 6 "ended by Android and opened again"; adb shell "ls /data/data/app.drawslop/files/Drawslop/crashes.txt" 2>/dev/null | grep -q crashes && say "it calls that a crash" no || say "it does not call that a crash" ok
# A drawing from another app.
python3 - "$W/a.slop" "$W/two.slop" <<'Y'
import json,sys
d=json.load(open(sys.argv[1])); l=d['doc']['layers']; l[0]['items']=l[0]['items'][:2]; json.dump(d,open(sys.argv[2],'w'))
Y
# As an ordinary app would: Android hands out nothing that the administrator gives.
adb push "$W/two.slop" /data/local/tmp/two.slop > /dev/null; adb shell chmod 644 /data/local/tmp/two.slop; U=content://media/external/downloads; sh_() { adb shell "su 2000 sh -c '$1'"; }
sh_ "content insert --uri $U --bind _display_name:s:two.slop --bind mime_type:s:application/octet-stream"
I=$(sh_ "content query --uri $U --projection _id:_display_name" | grep two.slop | sed 's/.*_id=\([0-9]*\).*/\1/' | tail -1); sh_ "content write --uri $U/$I < /data/local/tmp/two.slop"
open; sleep 4; sh_ "am start -a android.intent.action.VIEW -d $U/$I -t application/octet-stream --grant-read-uri-permission app.drawslop"; sleep 9; snap h6-opened; home; is 2 "a drawing opened from outside"; open; sleep 5
# A real keyboard: a name with letters that are not in English. Ctrl Z takes the last line back.
line 800 500 1600 700 600; sleep 1; adb shell input keycombination 113 54; sleep 3; home; is 2 "Ctrl Z"
adb logcat -d > "$O/log.txt"; grep -E ' [IWEF] drawslop|FATAL|F DEBUG  ' "$O/log.txt" | cut -c1-240 | tail -60; grep -q 'FATAL\|SIGSEGV\|SIGABRT' "$O/log.txt" && say "something crashed" no
[ $bad = 0 ] && echo "ALL OK"; exit $bad
