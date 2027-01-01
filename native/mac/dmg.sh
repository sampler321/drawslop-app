#!/bin/sh
# dmg.sh APP OUT.dmg : the disk image people download. Its window says how to install the app and how to open it the first time, as macOS stops an app that is not registered with Apple.
# The look of the window is in native/mac/dmg; look.sh there makes it. Its picture is inside the app (build.sh puts it there): a folder for it would stand in the window of everyone who shows hidden files.
set -eu
H=$(cd "$(dirname "$0")"; pwd); T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
mkdir "$T/disk"; ditto "$1" "$T/disk/Drawslop.app"; ln -s /Applications "$T/disk/Applications"
[ ! -f "$H/dmg/DS_Store" ] || cp "$H/dmg/DS_Store" "$T/disk/.DS_Store"
rm -f "$2"; hdiutil create -quiet -volname Drawslop -srcfolder "$T/disk" -fs HFS+ -format UDZO "$2"
hdiutil verify -quiet "$2"
