python -m pip -q install pillow; cp "$APP" "$(dirname "$APP")/Robot-test.exe"; cp "$(dirname "$APP")"/*.dll . 2>/dev/null
HOST=win LAYERS= ALL=1 LIGHT=1 STEPS=12 EXPORTS=1000000 LONGEST=800 python native/linux/random_try.py play "$(dirname "$APP")/Robot-test.exe" "$OUT/r" 50008 50009 50010 50011 50012 50013 50014 50015; echo "robots $?"; true
