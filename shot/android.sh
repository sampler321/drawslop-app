#!/bin/bash
# android.sh APK SCRIPT OUT [drawing] : plays a script on the tablet GitHub's computer plays
set -u; A=$1 S=$2; mkdir -p $3; O=$(realpath $3); W=$(mktemp -d); export ANDROID_AVD_HOME=$W/avd; mkdir -p "$ANDROID_AVD_HOME"
M=$ANDROID_HOME/cmdline-tools/latest/bin; I="system-images;android-36;google_apis;x86_64"; yes | "$M/sdkmanager" emulator platform-tools "$I" > /dev/null
echo no | "$M/avdmanager" create avd -n t -k "$I" -d pixel_c > /dev/null; export PATH=$ANDROID_HOME/platform-tools:$PATH
"$ANDROID_HOME/emulator/emulator" -avd t -no-window -no-audio -no-boot-anim -no-snapshot -no-metrics -gpu swiftshader_indirect -feature GuestAngle,GLESDynamicVersion -memory 4096 > $W/emu.log 2>&1 &
timeout 200 adb wait-for-device || { cp $W/emu.log $O/emu.log; tail -20 $W/emu.log; exit 1; }
for i in $(seq 1 100); do [ "$(adb shell getprop sys.boot_completed 2>/dev/null | tr -d '\r')" = 1 ] && break; sleep 2; done
adb root > /dev/null; sleep 4; adb wait-for-device; adb shell settings put secure immersive_mode_confirmations confirmed; adb shell setprop debug.angle.feature_overrides_enabled exposeES32ForTesting:exposeNonConformantExtensionsAndVersions
B=$(ls -d "$ANDROID_HOME"/build-tools/* | tail -1); keytool -genkeypair -keystore $W/k -storepass try123 -alias a -keyalg RSA -validity 99 -dname CN=t 2>/dev/null; "$B/apksigner" sign --ks $W/k --ks-pass pass:try123 --out $W/a.apk $A || exit 1; timeout 120 adb install $W/a.apk || exit 1; D=/data/data/app.drawslop/files/Drawslop; U=$(adb shell stat -c %u:%g /data/data/app.drawslop | tr -d '\r'); adb shell mkdir -p $D/bench
adb push $S /data/local/tmp/p.txt > /dev/null; adb shell cp /data/local/tmp/p.txt $D/p.txt; [ -z "${4:-}" ] || { adb push $4 /data/local/tmp/o.slop > /dev/null; adb shell cp /data/local/tmp/o.slop $D/bench/autosave.slop; }
adb shell "chown -R $U /data/data/app.drawslop/files; restorecon -R /data/data/app.drawslop/files"; adb logcat -c; adb shell am start -n app.drawslop/.Main --es script p.txt --ez keep true > /dev/null
for i in $(seq 1 200); do sleep 3; adb logcat -d -s drawslop | grep -q 'BENCH done' && break; [ $i -lt 8 ] || adb shell pidof app.drawslop > /dev/null || { echo "THE APP ENDED"; break; }; done
sleep 2; adb logcat -d | grep -E ' drawslop|FATAL|F DEBUG|libc ' > $O/log.txt; adb pull $D/bench $W/bench > /dev/null; cp $W/bench/*.png $O/ 2>/dev/null; cp $W/bench/autosave.slop $O/after.slop 2>/dev/null; ls $O; n=$(grep -c '^snap' $S); m=$(ls $O/*.png 2>/dev/null | wc -l); echo "PLAY: $m of $n pictures"; r=0
[ ! -f shot/extra.sh ] || { OUT=$O DATA=$D timeout 600 bash shot/extra.sh 2>&1 | tee $O/extra.txt; r=${PIPESTATUS[0]}; echo "EXTRA: ended $r"; }
adb shell dumpsys SurfaceFlinger | grep -i "GLES:" > $O/gles.txt; cp $W/emu.log $O/emu.log; adb emu kill > /dev/null 2>&1; [ $m -ge $n ] && [ $r = 0 ]
