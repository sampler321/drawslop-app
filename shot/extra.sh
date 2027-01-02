python -m pip -q install pillow; cp "$APP" "$(dirname "$APP")/Robot-test.exe"; cp "$(dirname "$APP")"/*.dll . 2>/dev/null
HOST=win LAYERS=1 ALL=1 LIGHT=1 STEPS=12 EXPORTS=1000000 LONGEST=800 python native/linux/random_try.py play "$(dirname "$APP")/Robot-test.exe" "$OUT/r" 221 222 223 224 225 226 227 228 229 230; echo "robots $?"; true
