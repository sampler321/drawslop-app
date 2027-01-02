# the same play twice more: as it is, and with all of the window painted for every picture
for v in now all; do mkdir -p d-$v; cp shot/open.slop d-$v/autosave.slop; rm -f "$APP.log"; [ $v = now ] && unset DS_PAINTALL || export DS_PAINTALL=1
 sed "s#^snap .*#wait 1#" lines.txt > l-$v.txt; DS_DATA=$(cygpath -m "$PWD/d-$v") DS_SIZE=$(cat shot/size) DS_SCRIPT=$(cygpath -m "$PWD/l-$v.txt") timeout 400 "$APP" > /dev/null 2>&1; cp "$APP.log" "$OUT/app-$v.txt"; done
