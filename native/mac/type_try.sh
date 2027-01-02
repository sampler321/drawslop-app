#!/bin/sh
# type_try.sh APP FOLDER : letters that take more than one key, on a computer nobody sits at, for it takes the keyboard and switches others on. First as the system hands them over, which has to work everywhere;
# then with real keys: a dead key, a held key with its menu of accents, Japanese, Korean and Chinese. What the computer can't switch on is said, and is no failure. Pictures go to FOLDER: type-*.png what the app shows, screen-*.png with the system's own windows.
set -eu
P=$(cd "$1/Contents/MacOS"; pwd)/Drawslop; mkdir -p "$2"; O=$(cd "$2"; pwd); T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; bad=0
open_='wait 2500
99 0 0 0 0 0 0 17
wait 500
99 0 0 0 0 0 0 17
wait 500
99 0 0 0 0 0 0 4888
wait 3000'
run() { mkdir -p "$T/$1"; DS_DATA="$T/$1" DS_DIALOG= DS_SIZE=1000x700 DS_SCRIPT="$T/$1.txt" "$P" > "$O/type-$1.txt" 2>&1 & X=$!; i=0; while kill -0 $X 2>/dev/null; do sleep 1; i=$((i+1)); [ $((i%2)) = 1 ] && [ $i -gt 7 ] && [ $i -lt 40 ] && [ "$1" != calls ] && screencapture -x "$O/screen-$1-$i.png"; [ $i -lt 100 ] || { kill -9 $X; echo "$1: it hung"; exit 1; }; done; wait $X || { echo "$1: ended wrong"; tail -30 "$O/type-$1.txt"; exit 1; }; grep '^LETTERS\|^SOURCE' "$O/type-$1.txt" || true; }
# The words of the texts in the drawing that was kept.
words() { python3 - "$T/$1/autosave.slop" <<'P'
import json,sys
def walk(v,o):
    if isinstance(v,dict):
        for k,x in v.items():
            if k=='said': o.update(q['s'] for q in x if q.get('s'))
            walk(x,o)
    elif isinstance(v,list):
        for x in v: walk(x,o)
o=set();walk(json.load(open(sys.argv[1])),o);print('|'.join(sorted(o)))
P
}
is() { w=$(words "$1"); echo "$1: $w"; [ "$w" = "$2" ] || { echo "$1: not $2"; return 1; }; }
{ echo "$open_"; cat <<K
mark か
wait 300
mark かんじ
wait 500
snap $O/type-1.png
mark 漢字
wait 300
put 漢字
put e
swap é
wait 300
mark 하
mark 한
wait 500
snap $O/type-2.png
mark
put 😀
wait 600
snap $O/type-3.png
mark 글
hand 500 600 500 600 1
wait 800
K
} > "$T/calls.txt"; run calls; is calls "漢字é😀글" || bad=1
# The same while another window takes the keyboard for a moment, as a message of the system can: what is being put together goes on afterwards, and is not there twice.
sed 's/^mark かんじ$/elsewhere 100\nwait 200\nmark かんじ/; s/^mark 한$/elsewhere 100\nwait 200\nmark 한/' "$T/calls.txt" | sed "s/type-\([0-9]\)/type-else-\1/" > "$T/else.txt"; run else; grep -q "ELSEWHERE: typed in there 1, here 0" "$O/type-else.txt" || { echo "else: the other window did not take the keyboard"; bad=1; }; is else "漢字é😀글" || bad=1
# A dead key, then an arrow, which goes to the app: the last letter lands before the one that is there.
{ echo "$open_"; echo "source com.apple.keylayout.USInternational-PC"; echo "tap 39 0 40"; echo "tap 14 0 40"; echo "tap 7 0 40"; echo "tap 123 0 40"; echo "tap 6 0 40"; echo "wait 500"; } > "$T/dead.txt"; run dead
if grep -q 'now com.apple.keylayout.USInternational-PC' "$O/type-dead.txt"; then is dead "ézx" || bad=1; else echo "NOT TRIED: a dead key"; fi
{ echo "$open_"; echo "source com.apple.keylayout.US"; echo "tap 14 0 1500"; echo "wait 1500"; echo "tap 19 0 40"; echo "wait 800"; } > "$T/held.txt"; run held; w=$(words held); echo "held: $w"; case "$w" in é|è|ê|ë|ē|ė|ę|ě|ẽ) ;; *) echo "LOOK: a held key did not get its accent";; esac
lang() { { echo "$open_"; shift 0; for s in $2; do echo "source $s"; done; for k in $3; do echo "tap $k 0 40"; done; echo "wait 1200"; echo "snap $O/type-$1.png"; n=0; for k in $4; do echo "tap $k 0 40"; echo "wait 1200"; n=$((n+1)); echo "snap $O/type-$1-$n.png"; done; echo "real w 13 0"; echo "wait 5000"; } > "$T/$1.txt"; run "$1"; if grep -q "now ${2##* }" "$O/type-$1.txt"; then echo "$1: $(words "$1") (wanted: $5)"; [ "$(words "$1")" = "$5" ] || echo "LOOK: $1 is not what was wanted"; else echo "NOT TRIED: $1, this computer does not switch it on"; fi; }
lang japanese "com.apple.inputmethod.Kotoeri.RomajiTyping com.apple.inputmethod.Kotoeri.RomajiTyping.Japanese" "45 34 4 31 45" "49 36" 日本
lang korean "com.apple.inputmethod.Korean com.apple.inputmethod.Korean.2SetKorean" "5 40 1" "" 한
lang chinese "com.apple.inputmethod.SCIM com.apple.inputmethod.SCIM.ITABC" "45 34 4 0 31" "49" 你好
exit $bad
