#!/bin/sh
# crash_smoke.sh PROGRAM : ends the app in every bad way there is and looks whether it notes that down, and says nothing when it was closed on purpose.
set -eu
P=$(realpath "$1"); W=$(mktemp -d); echo "wait 500" > "$W/short"; awk 'BEGIN{for(i=0;i<9000;i++)print "wait 1000"}' > "$W/long"
go() { HOME="$T" DS_DATA="$T/d" DS_SIZE=640x480x1 DS_REAL=1 DS_CRASH=$1 DS_SCRIPT="$W/$2" timeout 60 "$P" > "$T/log" 2>&1 || true; }
try() { T="$W/$1"; mkdir -p "$T/d"; N="$T/d/crashes.txt"; go "$1" long; go none short
  if [ -z "$2" ]; then if [ -f "$N" ]; then echo "$1: noted, but it was closed on purpose"; cat "$N"; else echo "$1: nothing noted, as it should be"; echo ok > "$W/$1.ok"; fi; return 0; fi
  if ! grep -q "$2" "$N" 2>/dev/null; then echo "$1: not noted"; tail -20 "$T/log"; cat "$N" 2>/dev/null || true; return 0; fi
  if [ -n "$3" ] && ! grep -q "drawslop+" "$N"; then echo "$1: noted without the place"; cat "$N"; return 0; fi
  echo "$1: noted"; echo ok > "$W/$1.ok"; }
try segv SIGSEGV 1 & try abort SIGABRT 1 & wait; try check "check failed" 1 & try gone "closed from outside" "" & try asked "" "" & wait
n=$(ls "$W" | grep -c '\.ok$' || true); [ -n "${KEEP:-}" ] && cat "$W"/*/d/crashes.txt; rm -rf "$W"; [ "$n" = 5 ] || { echo "$n of 5"; exit 1; }
