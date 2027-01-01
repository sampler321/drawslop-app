#!/bin/sh
# look.sh APP : makes background.tiff and DS_Store again, after a change to background.swift or look.py. Both are kept in the project, so a build needs neither Finder nor Python packages.
set -eu
A=$(cd "$1"; pwd); cd "$(dirname "$0")"; T=$(mktemp -d); V=/Volumes/Drawslop
[ ! -e "$V" ] || { echo "$V is there already: eject it first"; exit 1; }
trap 'hdiutil detach -quiet "$V" 2>/dev/null || true; rm -rf "$T"' EXIT
swift background.swift "$T/1x.png" 1; swift background.swift "$T/2x.png" 2
tiffutil -cathidpicheck "$T/1x.png" "$T/2x.png" -out background.tiff
python3 -m venv "$T/venv"; "$T/venv/bin/pip" -q install ds_store==1.3.1 mac_alias==2.2.2
# The DS_Store has the path of the picture in it, so the disk has to be where it is for everyone.
ditto "$A" "$T/Drawslop.app"; cp background.tiff "$T/Drawslop.app/Contents/Resources/"; sh ../dmg.sh "$T/Drawslop.app" "$T/look.dmg"; hdiutil attach -quiet -nobrowse -readonly "$T/look.dmg"
"$T/venv/bin/python" look.py "$V" "$T/DS_Store"; mv "$T/DS_Store" DS_Store
