adb shell am force-stop app.drawslop; D=/data/data/app.drawslop/files/Drawslop; adb push shot/open.slop /data/local/tmp/o.slop > /dev/null; adb shell cp /data/local/tmp/o.slop $D/autosave.slop; U=$(adb shell stat -c %u:%g /data/data/app.drawslop | tr -d '\r'); adb shell "chown -R $U $D; restorecon -R $D"
s() { adb exec-out screencap -p > $OUT/$1.png; }
adb shell am start -n app.drawslop/.Main > /dev/null; sleep 25; s 0; adb shell dumpsys window | grep -q ImmersiveModeConfirmation && { adb shell input tap 1758 377; sleep 2; }
adb shell input tap 2388 62; sleep 2; s 1; adb shell input keyevent 4; sleep 2; adb shell input tap 2270 62; sleep 3; s 2; adb shell ls -la $D > $OUT/ls.txt; true
