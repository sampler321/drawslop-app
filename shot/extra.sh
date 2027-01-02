adb shell getprop ro.build.version.sdk
adb shell 'ls -l /system/fonts /product/fonts 2>/dev/null' | grep -i "cjk\|hans\|goth\|serif"
adb shell 'ls /system/fonts | wc -l'
adb pull /system/fonts/NotoSansCJK-Regular.ttc cjk.ttc > /dev/null
python3 - <<'P'
import struct
b=open('cjk.ttc','rb').read();n=struct.unpack('>I',b[8:12])[0];print(len(b),n)
for k in range(n):
    a=struct.unpack('>I',b[12+4*k:16+4*k])[0];m=struct.unpack('>H',b[a+4:a+6])[0];print(k,b[a:a+4],[(b[a+12+16*i:a+16+16*i].decode(),)+struct.unpack('>II',b[a+20+16*i:a+28+16*i]) for i in range(m)])
P
