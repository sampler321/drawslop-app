python -m pip -q install pillow; cp "$APP" "$(dirname "$APP")/Robot-test.exe"; cp "$(dirname "$APP")"/*.dll . 2>/dev/null
HOST=win ALL=1 LIGHT=1 STEPS=12 EXPORTS=1000000 LONGEST=800 python native/linux/random_try.py play "$(dirname "$APP")/Robot-test.exe" "$OUT/r" 23024 23025 23026 23027 23028 23029 23030 23031; echo "robots $?"; true
