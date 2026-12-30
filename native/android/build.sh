#!/bin/sh
# Builds target/android/Drawslop.apk for Android tablets: Blood -> LLVM IR -> objects, the host with the NDK, then packed and signed without Gradle.
# Usage: native/android/build.sh [install]     BRUSHES=folder adds brush sets for the first start
#   for release.sh: RELEASE=1 (not debuggable, no symbols, any 64-bit processor), VERSION and CODE, ICON=picture.png
# Needs: Android SDK with NDK, platform 34 and build tools; a JDK; Python 3; glslang and spirv-cross.
set -e
cd "$(dirname "$0")/../.."
export ANDROID_HOME=${ANDROID_HOME:-$HOME/Library/Android/sdk}
JH=${JAVA_HOME:-$(/usr/libexec/java_home)}; export JAVA_HOME="$JH" PATH="$JH/bin:$PATH"
NDK=${ANDROID_NDK_HOME:-$(ls -d "$ANDROID_HOME"/ndk/* | tail -1)}; export ANDROID_NDK_HOME="$NDK"
BIN=$(ls -d "$NDK"/toolchains/llvm/prebuilt/*/bin); BT=$(ls -d "$ANDROID_HOME"/build-tools/* | tail -1); JAR=$ANDROID_HOME/platforms/android-34/android.jar
BLOOD=${BLOOD:-$(command -v blood || ls -d "$HOME"/.blood/toolchains/*/blood | tail -1)}
B=target/android; W=$B/run-$$; mkdir -p $W/classes $W/apk $W/res/mipmap-xxxhdpi
native/android/shaders.sh "$PWD/$W/sh" & SH=$!
# The only kind of processor that Blood builds for on Android.
ABIS=${ABIS:-arm64-v8a}
for ABI in $ABIS; do
case $ABI in arm64-v8a) TRIPLE=aarch64-linux-android; CPU="-mcpu=cortex-a78"; [ -n "$RELEASE" ] && CPU="-march=armv8-a -mtune=cortex-a78";; *) echo "unknown kind of processor: $ABI"; exit 1;; esac; export CPU
# Nothing of this computer's folders goes into the app.
MAP="-ffile-prefix-map=$PWD=. -ffile-prefix-map=$NDK=ndk -ffile-prefix-map=$HOME=."; export MAP
# The app's own code is only compiled again when it changed.
export O=$B/app-$( (cat src/*.blood package.blood native/android/build.sh; echo "$ABI $CPU") | shasum | cut -c1-16)
if [ ! -f $O/done ]; then
mkdir -p $O/obj
"$BLOOD" build drawslop.main --emit-ir --target $TRIPLE -o $O/ir
# Java owns main(); the app runs on its own thread as blood_main. New source files change the number in front of the start file.
ENTRY=$(basename $O/ir/*-entry.ll); export ENTRY; sed 's/@main(/@blood_main(/' $O/ir/$ENTRY > $O/entry.ll; FLAGS=$(sed -n 's/^cflags: //p' $O/ir/MANIFEST.txt); export FLAGS BIN
ls $O/ir | grep '\.ll$' | xargs -P ${JOBS:-8} -n1 sh -c 'F="$O/ir/$0"; [ "$0" = "$ENTRY" ] && F="$O/entry.ll"; "$BIN/clang" -c $FLAGS $CPU $MAP "$F" -o "$O/obj/$0.o"'
touch $O/done; fi
wait $SH
mkdir -p $W/apk/lib/$ABI; L=$W/apk/lib/$ABI/libdrawslop.so
"$BIN/${TRIPLE}30-clang++" -std=c++17 -O2 -fPIC -w -Wno-missing-field-initializers $CPU $MAP -I$W/sh -shared -o $L -x c++ native/host_win.cpp -x none $O/obj/*.o -static-libstdc++ -Wl,--no-undefined -Wl,--wrap=uname -Wl,--gc-sections -Wl,-z,max-page-size=16384 -Wl,-soname,libdrawslop.so -lEGL -lGLESv3 -landroid -llog -lm
# The names of its parts stay here, to read a crash with; they are not in the app.
if [ -n "$RELEASE" ]; then mkdir -p $B/symbols; cp $L $B/symbols/libdrawslop-${VERSION:-0}-$ABI.so; "$BIN/llvm-strip" --strip-all -R .comment $L; fi
done
javac -nowarn -Xlint:-options -source 11 -target 11 -classpath "$JAR" -d $W/classes $(find native/android/java -name '*.java') 2>&1 | grep -v '^Note' || true
"$BT/d8" --release --min-api 30 --lib "$JAR" --output $W/apk $(find $W/classes -name '*.class')
# The icon: the picture itself, and for the launcher, which cuts every icon to its own shape, the picture on a ground of the first colour in icon.svg.
cp "${ICON:-assets/icon-512.png}" $W/res/mipmap-xxxhdpi/icon.png; cp $W/res/mipmap-xxxhdpi/icon.png $W/res/mipmap-xxxhdpi/icon_full.png; mkdir -p $W/res/mipmap-anydpi-v26 $W/res/values
GROUND=$(grep -o 'fill="#[0-9a-fA-F]\{6\}"' assets/icon.svg | head -1 | cut -d'"' -f2)
[ -n "$GROUND" ] || { echo "no colour like fill=\"#0b0b0c\" in assets/icon.svg for the ground of the icon"; exit 1; }
echo "<resources><color name=\"ground\">$GROUND</color></resources>" > $W/res/values/colors.xml
echo '<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android"><background android:drawable="@color/ground"/><foreground><inset android:drawable="@mipmap/icon_full" android:inset="16.67%"/></foreground></adaptive-icon>' > $W/res/mipmap-anydpi-v26/icon.xml
if [ -n "$BRUSHES" ]; then mkdir -p $W/apk/assets/Brushes/pics; cp "$BRUSHES"/*.slopbrush $W/apk/assets/Brushes/; if [ -d "$BRUSHES/pics" ]; then cp -R "$BRUSHES/pics/." $W/apk/assets/Brushes/pics/; fi; fi
"$BT/aapt2" compile --dir $W/res -o $W/res.zip
cp native/android/AndroidManifest.xml $W/; [ -n "$RELEASE" ] && sed -i.was 's/ android:debuggable="true"//' $W/AndroidManifest.xml
"$BT/aapt2" link -o $W/base.apk ${ID:+--rename-manifest-package $ID} --manifest $W/AndroidManifest.xml -I "$JAR" ${VERSION:+--version-name $VERSION --version-code $CODE --replace-version} $([ -d $W/apk/assets ] && echo "-A $W/apk/assets") $W/res.zip
(cd $W/apk && zip -q -0 -r ../base.apk lib && zip -q ../base.apk classes.dex)
# Not zipalign: before build tools 35 it can not lay code on 16 KB, and tablets with pages of that size then do not start the app.
python3 native/android/align.py $W/base.apk $W/aligned.apk
# UNSIGNED=1: signed somewhere else, where the key is (sign.sh).
if [ -n "$UNSIGNED" ]; then cp $W/aligned.apk $B/Drawslop-unsigned.apk; python3 native/android/align.py -c $B/Drawslop-unsigned.apk; echo "built $B/Drawslop-unsigned.apk"; exit 0; fi
# One key for good: Android only updates an app that is signed with the key it came with. Which one is said in a file outside the source, see release.sh.
# Without it the app gets a key made here, good enough to try it on a tablet of your own.
SET=${DRAWSLOP_ANDROID:-$HOME/.config/drawslop/android.sh}; [ ! -f "$SET" ] || . "$SET"
if [ -z "$KEYSTORE" ]; then [ -z "$RELEASE" ] || { echo "no key to sign a release with: say KEYSTORE and KEYPASS in $SET"; exit 1; }
  KEYSTORE=$B/own.keystore; KEYPASS=$B/own.pass; [ -f $KEYSTORE ] || (umask 077; openssl rand -hex 24 > $KEYPASS; keytool -genkeypair -keystore $KEYSTORE -storepass:file $KEYPASS -alias drawslop -keyalg RSA -keysize 2048 -validity 20000 -dname CN=Drawslop >/dev/null 2>&1); fi
"$BT/apksigner" sign --ks "$KEYSTORE" --ks-pass "file:$KEYPASS" --out $B/Drawslop.apk $W/aligned.apk
python3 native/android/align.py -c $B/Drawslop.apk
echo "built $B/Drawslop.apk"
if [ "$1" = install ]; then "$ANDROID_HOME/platform-tools/adb" install -r $B/Drawslop.apk; fi
