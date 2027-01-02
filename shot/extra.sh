if [ -n "$APP" ]; then cp data/session-*.slop "$OUT"/; else adb pull $DATA/bench /tmp/b > /dev/null; cp /tmp/b/session-*.slop "$OUT"/; fi; ls "$OUT" | grep -c session; true
