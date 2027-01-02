#!/bin/sh
# water_smudge_smoke.sh PROGRAM : watercolour is the last thing on a layer and one smudges beside it. All the time the pen is down that watercolour has to be there, and after it is lifted as well, also
# on a slow chip (it was gone from the page until the pen was lifted).
set -eu
P=$(realpath "$1"); T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
python3 - "$T" <<'E2'
import sys
T=sys.argv[1];o=['wait 1500']
def tap(x,y):o.extend([f'10 0 1 0 {x} {y} 0',f'1 0 1 0 {x} {y} .5',f'3 0 1 0 {x} {y} .5','wait 600'])
def line(a,b,c,d,lift=True):
    o.append(f'1 0 1 0 {a} {b} .6')
    for i in range(1,17):o.extend([f'2 0 1 0 {a+(c-a)*i/16} {b+(d-b)*i/16} .7','wait 12'])
    if lift:o.extend([f'3 0 1 0 {c} {d} .6','wait 300'])
def key(k):o.extend([f'5 0 0 0 0 0 0 {k}',f'6 0 0 0 0 0 0 {k}','wait 300'])
# a line to smudge, then the live watercolour brush from the list
line(300,650,900,650);tap(387,25);tap(225,499);tap(512,248);key(27)
line(300,400,900,400);o.extend(['wait 2500',f'snap {T}/before.png','wait 300'])
key(83);line(500,620,700,690,False);o.extend([f'snap {T}/down.png','wait 200',f'snap {T}/down2.png','3 0 1 0 700 690 .5','wait 40',f'snap {T}/up.png','wait 2500',f'snap {T}/rest.png','wait 300'])
open(T+'/s','w').write('\n'.join(o)+'\n')
E2
for S in 0 3; do rm -rf "$T/d"; mkdir "$T/d"
HOME="$T" DS_DATA="$T/d" DS_SIZE=1280x900x1 DS_SCRIPT="$T/s" DS_SLOW=$S LIBGL_ALWAYS_SOFTWARE=1 timeout 120 "$P" > "$T/log" 2>&1 || { tail -20 "$T/log"; echo "it ended wrong"; exit 1; }
[ -z "${PICS:-}" ] || for n in before down down2 up rest; do cp "$T/$n.png" "$PICS/$n$S.png"; done
python3 - "$T" "$S" <<'E2'
import sys,zlib,struct
def png(p):
    b=open(p,'rb').read();i=8;z=b''
    while i<len(b):
        n,t=struct.unpack('>I4s',b[i:i+8]);q=b[i+8:i+8+n];i+=12+n
        if t==b'IHDR':w,h,d,c=struct.unpack('>IIBB',q[:10])
        if t==b'IDAT':z+=q
    k={2:3,6:4}[c];r=zlib.decompress(z);s=w*k;o=[];u=bytearray(s)
    for y in range(h):
        f=r[y*(s+1)];v=bytearray(r[y*(s+1)+1:(y+1)*(s+1)])
        for x in range(s):
            a=v[x-k] if x>=k else 0;b_=u[x];c_=u[x-k] if x>=k else 0
            if f==1:v[x]=(v[x]+a)&255
            elif f==2:v[x]=(v[x]+b_)&255
            elif f==3:v[x]=(v[x]+(a+b_)//2)&255
            elif f==4:
                e=a+b_-c_;A,B,C=abs(e-a),abs(e-b_),abs(e-c_);v[x]=(v[x]+(a if A<=B and A<=C else b_ if B<=C else c_))&255
        o.append(v);u=v
        if y>420:break
    return o,k
def paint(n):
    o,k=png(f'{sys.argv[1]}/{n}.png');return sum(min(o[400][x*k:x*k+3])<200 for x in range(320,880))
first=paint('before')
if first<500:print('the watercolour is not there to begin with:',first);sys.exit(1)
for n in('down','down2','up','rest'):
    if paint(n)<first*.95:print(f'the watercolour is gone at "{n}" (slow: {sys.argv[2]}): {paint(n)} of {first}');sys.exit(1)
E2
done; echo "watercolour stays while one smudges"
