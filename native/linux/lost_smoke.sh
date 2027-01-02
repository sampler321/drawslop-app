#!/bin/sh
# lost_smoke.sh PROGRAM : the graphics go away while it runs. It closes, which saves, and starts again with the drawing open; here they go away every time, and after the fourth it stays closed.
set -eu
P=$(realpath "$1"); T=$(mktemp -d); mkdir "$T/d"; trap 'rm -rf "$T" 2>/dev/null || { sleep 3; rm -rf "$T" 2>/dev/null || true; }' EXIT
{ echo "wait 1500"; echo "1 1 7 0 300 300 .4"; for x in 320 340 360 380 400 420 440; do echo "2 1 7 0 $x 320 .6"; done; echo "lost"; } > "$T/s" # the pen is still down: its line stays
HOME="$T" DS_DATA="$T/d" DS_SIZE=900x700x1 DS_SCRIPT="$T/s" DS_LOST=0 LIBGL_ALWAYS_SOFTWARE=1 timeout 60 "$P" > "$T/log" 2>&1 || { tail -20 "$T/log"; echo "it ended wrong"; exit 1; }
i=0; while ! grep -q "four times in a row" "$T/log"; do i=$((i+1)); [ $i -lt 180 ] || { tail -30 "$T/log"; echo "it was not started again"; exit 1; }; sleep .5; done; sleep 3
n=$(grep -c "graphics lost" "$T/log"); k=$(python3 -c "import json,sys; d=json.load(open(sys.argv[1])); print(sum(len(l['items']) for l in d['doc']['layers']))" "$T/d/autosave.slop")
[ "$n" = 4 ] && [ "$k" = 4 ] || { tail -30 "$T/log"; echo "$n starts, not 4, and $k lines in the drawing, not 4"; exit 1; }
echo "graphics that go away: started again, and every line is there"
