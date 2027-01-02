python -m pip -q install pillow; cp "$APP" "$(dirname "$APP")/Robot-test.exe"; cp "$(dirname "$APP")"/*.dll . 2>/dev/null
HOST=win ALL=1 LIGHT=1 STEPS=12 EXPORTS=1000000 LONGEST=800 python native/linux/random_try.py play "$(dirname "$APP")/Robot-test.exe" "$OUT/r" 23032 23033 23034 23035 23036 23037 23038 23039; echo "robots $?"; true
