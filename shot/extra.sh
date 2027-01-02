ls -la "$(dirname "$APP")"; cp "$APP.log" "$OUT/app.txt" || cp "$(dirname "$APP")"/*.log "$OUT/app.txt"
