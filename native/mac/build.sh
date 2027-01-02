#!/bin/sh
# Builds Drawslop.app for the Mac: target/mac/Drawslop.app, Drawslop-mac.dmg for people to download and Drawslop-mac.zip for the app to update itself from. On a Mac with Xcode or its command line tools, and Blood.
#   IR=folder         has what Blood makes of the app already, in aarch64 and x86_64, made on another computer (see .github/workflows/mac.yml): Blood is not needed then
#   VERSION=0.1.1761   what it calls itself      ARCHS="arm64 x86_64"   for which processors
# It is signed without an Apple account ("ad hoc"), so a Mac asks before it opens one that was downloaded.
set -e
cd "$(dirname "$0")/../.."
# macOS 26 and newer draw the red, yellow and green buttons the old way for an app that was built with an older SDK.
[ "$(xcrun --sdk macosx --show-sdk-version | cut -d. -f1)" -ge 26 ] || echo "note: the SDK is older than macOS 26, so the buttons of the window will look old"
[ -n "$IR" ] || BLOOD=${BLOOD:-$(command -v blood || ls -d "$HOME"/.blood/toolchains/*/blood | tail -1)}
V=${VERSION:-0.1.0} O=target/mac SDK=$(xcrun --sdk macosx --show-sdk-path) MIN=14.0
rm -rf $O/Drawslop.app $O/Drawslop-mac.zip; mkdir -p $O; BINS=
for A in ${ARCHS:-arm64 x86_64}; do
  T=$A; [ $A = arm64 ] && T=aarch64
  D=$O/$A; rm -rf $D; mkdir -p $D/obj
  if [ -n "$IR" ]; then cp -R "$IR/$T" $D/ir; else "$BLOOD" build drawslop.main --emit ir --target $T-apple-darwin -o $D/ir; fi
  # AppKit owns main(); the app runs on its own thread as blood_main.
  sed -i '' 's/@main(/@blood_main(/' $D/ir/*-entry.ll
  if [ $A = x86_64 ]; then sh native/mac/names.sh $D/ir; fi
  FLAGS="$(sed -n 's/^cflags: //p' $D/ir/MANIFEST.txt) -isysroot $SDK -target $A-apple-macos$MIN"; export FLAGS D
  ls $D/ir | grep '\.ll$' | xargs -P ${JOBS:-$(sysctl -n hw.ncpu)} -n1 sh -c 'xcrun clang -Wno-override-module -c $FLAGS "$D/ir/$0" -o "$D/obj/$0.o"'
  xcrun clang++ -isysroot $SDK -target $A-apple-macos$MIN -std=c++20 -fobjc-arc -O2 -DDRAWSLOP_MAC -c native/ios/host_ios.mm -o $D/obj/host.o
  xcrun clang++ -isysroot $SDK -target $A-apple-macos$MIN -Wl,-dead_strip $D/obj/*.o -framework AppKit -framework Carbon -framework Metal -framework QuartzCore -framework CoreText -framework ImageIO -framework CoreGraphics -framework Foundation -framework UniformTypeIdentifiers -o $D/Drawslop
  xcrun strip -S $D/Drawslop; BINS="$BINS $D/Drawslop"
done
P=$O/Drawslop.app/Contents; mkdir -p $P/MacOS $P/Resources; lipo -create $BINS -output $P/MacOS/Drawslop
sed "s/__VERSION__/$V/g; s/__MIN__/$MIN/" native/mac/Info.plist > $P/Info.plist; plutil -lint -s $P/Info.plist
cp native/mac/Drawslop.icns native/mac/dmg/background.tiff LICENSE THIRD-PARTY.md $P/Resources/
codesign --force --sign - --timestamp=none $O/Drawslop.app; codesign --verify --strict $O/Drawslop.app
(cd $O && ditto -c -k --keepParent Drawslop.app Drawslop-mac.zip); native/mac/dmg.sh $O/Drawslop.app $O/Drawslop-mac.dmg; echo "built $O/Drawslop.app: $(lipo -archs $P/MacOS/Drawslop), $(du -h $O/Drawslop-mac.zip | cut -f1)"
