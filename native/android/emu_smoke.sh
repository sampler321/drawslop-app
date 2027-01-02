#!/bin/bash
# emu_smoke.sh APK FOLDER [NEXT] : on GitHub, puts the app on an Android 16 tablet that this computer plays, draws, goes back, opens it again. Pictures and the log go to FOLDER. NEXT: the same app with a higher number: then only whether it renews itself is tried, see update_try.sh.
# Drawslop needs OpenGL ES 3.2, which the emulator only has with Google's ANGLE inside, told to show it, on Mesa's software chip.
set -u
A=$(realpath "$1"); mkdir -p "$2"; O=$(realpath "$2"); W=$(mktemp -d); export ANDROID_AVD_HOME=$W/avd; mkdir -p "$ANDROID_AVD_HOME"
B=$(ls -d "$ANDROID_HOME"/build-tools/* | tail -1); keytool -genkeypair -keystore "$W/k" -storepass try123 -alias a -keyalg RSA -validity 99 -dname CN=t 2>/dev/null
"$B/apksigner" sign --ks "$W/k" --ks-pass pass:try123 --out "$W/a.apk" "$A" || exit 1
S=$ANDROID_HOME/cmdline-tools/latest/bin; VER=36; case "${PART:-}" in robots|tablet) VER=34;; esac; I="system-images;android-$VER;google_apis;x86_64"; yes | "$S/sdkmanager" emulator platform-tools "$I" > /dev/null
echo no | "$S/avdmanager" create avd -n t -k "$I" -d pixel_c > /dev/null; export PATH=$ANDROID_HOME/platform-tools:$PATH
"$ANDROID_HOME/emulator/emulator" -avd t -no-window -no-audio -no-boot-anim -no-snapshot -no-metrics -gpu lavapipe -feature GuestAngle,GLESDynamicVersion -memory 4096 > "$O/emulator.log" 2>&1 &
timeout 200 adb wait-for-device || { tail -20 "$O/emulator.log"; exit 1; }
for i in $(seq 1 100); do [ "$(adb shell getprop sys.boot_completed 2>/dev/null | tr -d '\r')" = 1 ] && break; sleep 2; done
adb root > /dev/null; sleep 4; adb wait-for-device; adb shell settings put secure immersive_mode_confirmations confirmed
adb shell setprop debug.angle.feature_overrides_enabled exposeES32ForTesting:exposeNonConformantExtensionsAndVersions
[ "${PART:-}" != robots ] || { "$(dirname "$0")/robots_try.sh" "$W/a.apk" "$O"; R=$?; adb emu kill > /dev/null 2>&1; exit $R; }
[ "${PART:-}" != tablet ] || { timeout 120 adb install "$W/a.apk" || exit 1; N=$((${GITHUB_RUN_NUMBER:-1} * 10)); STEPS=8 timeout 560 python3 "$(dirname "$0")/tablet_try.py" "$O" $N $((N + 1)) $((N + 2)); R=$?; adb emu kill > /dev/null 2>&1; [ $R != 124 ] || { echo "out of time"; R=0; }; exit $R; } # at random: turned, left, another size, in the middle of a stroke
[ "${PART:-}" != hands ] || { "$(dirname "$0")/hands_try.sh" "$W/a.apk" "$O"; R=$?; adb emu kill > /dev/null 2>&1; exit $R; } # the same tablet, other things to try
[ -z "${3:-}" ] || { "$(dirname "$0")/update_try.sh" "$W/a.apk" "$3" "$O" "$W/k"; R=$?; adb logcat -d > "$O/log.txt"; adb emu kill > /dev/null 2>&1; exit $R; }
timeout 120 adb install "$W/a.apk" || exit 1; adb logcat -c
bad=0; say() { echo "$1"; [ "$2" = ok ] || bad=1; }
pid() { adb shell pidof app.drawslop | tr -d '\r'; }
front() { adb shell dumpsys activity activities | grep -m1 -E 'topResumedActivity|mResumedActivity' | grep -q app.drawslop; }
snap() { adb exec-out screencap -p > "$O/$1.png"; }
open() { adb shell am start -n app.drawslop/.Main > /dev/null; }
open; for i in $(seq 1 30); do adb logcat -d | grep -q 'drawslop: first picture' && break; sleep 2; done; sleep 12; P=$(pid)
[ -n "$P" ] && say "it runs" ok || say "it does not run" no
snap 1-start
# Android's own notice about full screen can come all the same, and takes the first Back.
adb shell dumpsys window | grep -q ImmersiveModeConfirmation && { adb shell input tap 1758 377; sleep 2; }
for y in 500 800 1100; do adb shell input stylus swipe 700 $y 1700 $((y + 200)) 900; sleep 1; done; sleep 4; snap 2-drawn
cmp -s "$O/1-start.png" "$O/2-drawn.png" && say "nothing was drawn" no || say "it draws" ok
adb shell input keyevent KEYCODE_BACK; sleep 5; snap 3-back; front && say "Back: still here, on the home page" ok || say "Back left the app at once" no
adb shell input keyevent KEYCODE_BACK; sleep 5; snap 4-left; front && say "Back on the home page did not leave" no || say "Back again leaves" ok
[ "$(pid)" = "$P" ] && say "it was the same process all along" ok || say "the app ended: $P, now $(pid)" no
adb shell am force-stop app.drawslop; sleep 2; open; sleep 20; snap 5-again; [ -n "$(pid)" ] && say "it opens again" ok || say "it does not open again" no
# A crash: it says so at the next start, keeps a note, and the note can be sent from the share menu. Places on a pixel_c: 2.39 dots to one of the interface.
adb shell kill -SEGV "$(pid)"; sleep 4; open; sleep 14; snap 6-crashed; N=$(adb shell find /data/data/app.drawslop /data/user/0/app.drawslop /storage/emulated/0/Android/data/app.drawslop -name crashes.txt 2>/dev/null | head -1 | tr -d '\r')
[ -n "$N" ] && adb shell cat "$N" | grep -q SIGSEGV && say "the crash is written down" ok || say "no note of the crash" no
adb shell input tap 2388 62; sleep 2; snap 7-menu; adb shell input tap 2090 1477; sleep 5; snap 8-send
adb shell dumpsys activity activities | grep -m1 -E 'topResumedActivity|mResumedActivity' | grep -qiE 'chooser|resolver|intentresolver' && say "the note can be sent" ok || say "the note can not be sent" no
# Names in other scripts, with Android's own fonts: 9-letters.png is to be looked at.
D=$(adb shell find /data/data/app.drawslop /data/user/0/app.drawslop /storage/emulated/0/Android/data/app.drawslop -name autosave.slop 2>/dev/null | head -1 | tr -d '\r'); D=${D%/*}; adb shell am force-stop app.drawslop; adb shell mkdir -p "$D/Brushes"
i=0; for n in "水彩ブラシ 한글 中文" "Кисти Łódź Ελλ"; do i=$((i+1)); echo '{"presets":[{"name":"'"$n"'","group":5,"b":{}}]}' > "$W/s$i"; adb push "$W/s$i" "/data/local/tmp/s$i" > /dev/null; adb shell "cp /data/local/tmp/s$i '$D/Brushes/$n.slopbrush'"; done
adb shell "chown -R \$(stat -c %u:%g '$D') '$D/Brushes'; chmod -R 770 '$D/Brushes'; restorecon -R '$D/Brushes'"; open; sleep 16; adb shell input tap 672 62; sleep 4; snap 9-letters; cmp -s "$O/5-again.png" "$O/9-letters.png" && say "the list of brushes did not open" no; [ -n "$(pid)" ] && say "it runs with names in other scripts" ok || say "names in other scripts end it" no
# Ctrl Shift C puts the page on the clipboard as a picture; opened anew the app takes that for what another app copied, and Ctrl V makes it the photo to draw from.
adb shell input keycombination 113 59 31; sleep 6; adb shell am force-stop app.drawslop; sleep 2; open; sleep 16; adb shell input keycombination 113 50; sleep 6; snap 10-pasted
adb shell "ls '$D/Photos'" 2>/dev/null | grep -q . && say "copy as a picture, and paste it" ok || say "the picture was not pasted" no
adb logcat -d > "$O/log.txt"; grep -E ' [IWEF] drawslop|FATAL|F DEBUG  ' "$O/log.txt" | cut -c1-240 | tail -50
adb emu kill > /dev/null 2>&1; [ $bad = 0 ] && echo "ALL OK"; exit $bad
