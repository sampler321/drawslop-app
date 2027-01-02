#!/bin/sh
# hosts_check.sh : every function that src/host.blood asks for is there in the hosts of Windows, Linux, Android, iPad and Mac. Quick: only the text is looked at. Fails with the names of those that are missing.
command -v unifdef > /dev/null || { echo "install unifdef first" >&2; exit 2; }
cd "$(dirname "$0")/.."; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; bad=0
grep -ohE '= "ds_[a-z0-9_]+"' src/*.blood | grep -oE 'ds_[a-z0-9_]+' | sort -u > "$T/want"
for h in "Windows -D_WIN32 -U__ANDROID__ native/win" "Linux -U_WIN32 -U__ANDROID__ native/linux" "Android -U_WIN32 -D__ANDROID__ native/android"; do set -- $h; unifdef -t $2 $3 native/host_win.cpp > "$T/$1" || [ $? = 1 ]; cat $(find $4 native/win native -maxdepth 1 -name '*.h' -o -maxdepth 1 -name '*.c' -o -maxdepth 1 -name '*.cpp' | grep -v 'host_win.cpp\|host_stub\|native/host.h') >> "$T/$1"; done
for m in "iPad -UDRAWSLOP_MAC" "Mac -DDRAWSLOP_MAC"; do set -- $m; unifdef -t $2 native/ios/host_ios.mm > "$T/$1" || [ $? = 1 ]; cat native/ios/*.h native/update.h native/letters.h $([ $1 = Mac ] && ls native/mac/*) >> "$T/$1"; done
for h in Windows Linux Android iPad Mac; do for f in $(cat "$T/want"); do grep -qE "[a-z0-9_*]+ *\*? *\b$f\(" "$T/$h" || { echo "$h has no $f"; bad=1; }; done; done
# Every kind of file the app knows what to do with is taken by the hosts that go by the ending, see win/kinds.h.
for e in $({ sed -n '/fn App.take_file/,/^}/p' src/past.blood; sed -n '/fn is_font/,/^}/p' src/fonts.blood; sed -n '/fn is_procreate/,/^}/p' src/procreate.blood; grep 'const SWATCH_ENDS' src/swatches.blood; } | grep -oE '"\.[a-z]+"' | tr -d '".' | sort -u); do grep -q "\"$e\"" native/win/kinds.h || { echo "native/win/kinds.h has no $e"; bad=1; }; done
python3 native/ios/fast_check.py || bad=1
[ $bad = 0 ] && echo "every host has all $(wc -l < "$T/want") functions"; exit $bad
