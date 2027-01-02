#!/bin/bash
# update_try.sh OLD.apk NEXT.apk FOLDER KEYSTORE : on the tablet that emu_smoke.sh has running, the app finds a newer one in a list beside its drawings, brings it in with its own button and has Android put it in
# its place. Before that everything that can go wrong does. KEYSTORE is the throw-away key OLD is signed with. Pictures and the log go to FOLDER.
set -u
OLD=$1 O=$3 K=$4; W=$(mktemp -d); B=$(ls -d "$ANDROID_HOME"/build-tools/* | tail -1); N=app.drawslop; bad=0
say() { echo "$1"; [ "$2" = ok ] || bad=1; }
"$B/apksigner" sign --ks "$K" --ks-pass pass:try123 --out "$W/next.apk" "$2" || exit 1
keytool -genkeypair -keystore "$W/k2" -storepass try123 -alias a -keyalg RSA -validity 99 -dname CN=t 2>/dev/null; "$B/apksigner" sign --ks "$W/k2" --ks-pass pass:try123 --out "$W/other.apk" "$2" || exit 1
# The log begins anew for the next step; what there was is kept in the folder.
fresh() { adb logcat -d -s drawslop >> "$O/update.txt"; adb logcat -c; }
code() { adb shell dumpsys package $N | sed -n 's/.*versionCode=\([0-9]*\).*/\1/p' | head -1; }
snap() { adb exec-out screencap -p > "$O/$1.png"; }
is() { adb logcat -d -s drawslop | sed -n 's/.*update: \([0-9]*\)\r*$/\1/p' | tail -1; }
open() { adb shell am start -W -n $N/.Main "$@" > /dev/null; }
# Waits until the log has this, at most so many seconds.
sees() { local i; for i in $(seq 1 "$2"); do adb logcat -d -s drawslop | grep -q "$1" && return 0; sleep 1; done; return 1; }
# Presses what has this written on it.
press() { local i xy; for i in 1 2 3 4 5 6; do adb shell uiautomator dump /data/local/tmp/ui.xml > /dev/null 2>&1; xy=$(adb shell cat /data/local/tmp/ui.xml | grep -oiE "text=\"$1\"[^>]*bounds=\"\[[0-9]+,[0-9]+\]\[[0-9]+,[0-9]+\]\"" | head -1 | grep -oE '[0-9]+,[0-9]+\]\[[0-9]+,[0-9]+' | tr '][' ',,' | awk -F, '{print int(($1+$4)/2), int(($2+$5)/2)}'); [ -n "$xy" ] && { adb shell input tap $xy; return 0; }; sleep 2; done; echo "nothing says $1"; return 1; }
# The menu stays open, and its row for this is in the same place whatever it says.
row() { fresh; adb shell input tap 2090 1597; }
adb uninstall $N > /dev/null 2>&1

# One that a shop brought leaves this to the shop, and asks the website nothing: it would do so after twenty seconds.
adb push "$OLD" /data/local/tmp/old.apk > /dev/null; fresh; adb shell pm install --package-source 2 /data/local/tmp/old.apk > /dev/null; open; sees 'the shop or the website renews it' 30 && say "one from a shop does not renew itself" ok || say "one from a shop would renew itself" no
sleep 24; adb logcat -d -s drawslop | grep -q 'the list was read' && say "one from a shop asked the website" no; timeout 60 adb uninstall $N > /dev/null

# By itself it asks the website, over the real internet.
fresh; timeout 120 adb install "$OLD" > /dev/null || { echo "Android does not put it in"; exit 1; }; WAS=$(code); open; sees 'it can renew itself' 30 || say "it does not see that it can renew itself" no
sees 'the list was read' 50 && say "it asks the website" ok || say "no word from the website" no
# Something drawn, to be there again afterwards.
for y in 500 800 1100; do adb shell input stylus swipe 700 $y 1700 $((y + 200)) 900; sleep 1; done; sleep 3; adb shell input keyevent KEYCODE_HOME; sleep 4
D=$(adb shell find /data/user/0/$N/files -name autosave.slop | head -1 | tr -d '\r'); D=${D%/*}; [ -n "$D" ] || { echo "no drawing was saved"; exit 1; }; U=$(adb shell stat -c %u:%g "$D" | tr -d '\r'); R=/data/user/0/$N/cache/update
adb shell am force-stop $N; BIG=$(adb shell stat -c %s "$D/autosave.slop" | tr -d '\r')
# What the list says: a file and its sum. The app is opened with it and has found it.
list() { echo "android 0.1.$((WAS + 1)) $2 file://$D/$1" > "$W/latest.txt"; adb shell am force-stop $N; give "$W/latest.txt" latest.txt; fresh; open --es update latest.txt; sees 'first picture' 40; sleep 2; adb shell input tap 2388 62; sleep 1; adb shell input tap 2090 1597; sees 'the list was read' 30 || say "the list was not read" no; sleep 1; }
give() { adb push "$1" /data/local/tmp/give > /dev/null; adb shell "cp /data/local/tmp/give '$D/$2'; chown $U '$D/$2'; chmod 600 '$D/$2'; restorecon '$D/$2'"; }
sum() { sha256sum "$1" | cut -d' ' -f1; }
left() { adb shell ls $R 2>/dev/null | wc -l; }
fails() { row; sees "$2" 30; sleep 1; snap "$3"; [ "$(code)" = "$WAS" ] && [ "$(left)" = 0 ] && adb logcat -d -s drawslop | grep -q "$2" && [ -n "$(adb shell pidof $N)" ] && say "$1" ok || { say "NOT: $1" no; adb logcat -d -s drawslop | tail -15; }; }
list none.apk "$(sum "$W/next.apk")"; snap u1-found; fails "a file that is not there: nothing happens" 'FileNotFound' u2-broken
give "$W/next.apk" next.apk; give "$W/other.apk" other.apk; give "$OLD" old.apk
list next.apk "$(sum "$OLD")"; fails "a wrong sum is refused" 'came in' u3-sum
list other.apk "$(sum "$W/other.apk")"; fails "another key is refused" 'refused, another key' u4-key
list old.apk "$(sum "$OLD")"; fails "one that is not newer is refused" 'refused, not newer' u5-old
# A full tablet.
A=$(adb shell df -k /data | tail -1 | awk '{print $4}'); adb shell fallocate -l $((A - 22000))K /data/local/tmp/full; list next.apk "$(sum "$W/next.apk")"; fails "without room it says so" 'no room for' u6-full; adb shell rm -f /data/local/tmp/full; sleep 2

# The real one. Android does not allow it yet: the app explains, and goes to the switch.
list next.apk "$(sum "$W/next.apk")"; row; sees 'came in' 30 || say "it did not come in" no; sleep 1; row; sleep 1; snap u7-explained
press Cancel && sees 'update: 12' 10 && [ "$(code)" = "$WAS" ] && say "saying no leaves everything as it is" ok || say "saying no went wrong" no
sleep 1; row; sleep 1; press "Show the switch"; sleep 2; snap u8-switch
adb shell dumpsys activity activities | grep -m1 -E 'topResumedActivity|mResumedActivity' | grep -qi settings && say "it brings the person to the switch" ok || say "the switch is not on the screen" no
fresh; adb shell input keyevent KEYCODE_BACK; sees 'update: 12' 15 && say "back without it: nothing happens" ok || say "back without the switch went wrong" no
sleep 1; row; sleep 1; press "Show the switch"; sleep 2; press "Allow from this source"; sleep 1; snap u9-switched; fresh; adb shell input keyevent KEYCODE_BACK; sleep 1; snap u10-putting
for i in $(seq 1 60); do [ "$(code)" = $((WAS + 1)) ] && break; sleep 1; done
if [ "$(code)" = $((WAS + 1)) ]; then say "it renewed itself from $WAS to $(code)" ok; else say "it did not renew itself" no; snap u11-not; fi
adb logcat -d | grep -E 'update: |PackageInstaller|ActivityTaskManager.*drawslop' | cut -c1-220 | tail -25; adb logcat -d -s drawslop | grep -q 'Android says -1' && say "Android asked once more" no || say "Android asked nothing more" ok
sleep 4; snap u12-after; [ "$(adb shell stat -c %s "$D/autosave.slop" | tr -d '\r')" -ge $((BIG * 9 / 10)) ] && say "the drawing is still there" ok || say "the drawing is gone" no
fresh; open; sees 'it can renew itself' 30 && say "the new one can renew itself again" ok || say "the new one can not renew itself" no; sleep 6; snap u13-again; [ "$(left)" = 0 ] && say "nothing is left behind" ok || say "the file was left behind" no
fresh; rm -rf "$W"; [ $bad = 0 ] && echo "UPDATE OK"; exit $bad
