#!/bin/sh
# erase_try.sh APP FOLDER : rubs out through a full layer, twice: as ever, and with DS_NORUB=1, which paints all that a cut line touches (see ios/rub.h). While the pen is down, when it
# is up and after undo both have to show the same. The pictures go to FOLDER. Then once more in a layer with many smudges: those keep the paint they carried while the pen is down, so only
# what is there afterwards has to be the same. And watercolour with ink over it while it still runs (see ios/water.h): once it is still, the same as when that drawing is
# opened again. Pens are followed in real time here, so two runs of that are never the same.
set -eu
P=$(cd "$1/Contents/MacOS"; pwd)/Drawslop; mkdir -p "$2"; O=$(cd "$2"; pwd); T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; H=$(cd "$(dirname "$0")/../speed"; pwd)
S=${SCALE:-$(osascript -l JavaScript -e 'ObjC.import("AppKit"); $.NSScreen.mainScreen.backingScaleFactor')}
water() { awk -v s="$S" -v o="$O/erase-$1" 'function at(e,b,x,y,p){printf "%d 1 %d 0 %.1f %.1f %s\n",e,b,x*s,y*s,p}
        function tap(x,y){printf "10 0 1 0 %g %g 0\n1 0 1 0 %g %g 0.5\n3 0 1 0 %g %g 0.5\nwait 500\n",x*s,y*s,x*s,y*s,x*s,y*s}
        function brush(g,b){tap(387,26);tap(200,g);tap(500,b);print "5 0 0 0 0 0 0 27\n6 0 0 0 0 0 0 27\nwait 300"}
        function line(x,y,u,v,h,i){at(1,7,x,y,.5);for(i=1;i<=40;i++)at(2,7,x+(u-x)*i/40,y+(v-y)*i/40+h*sin(i/6),.6);at(3,7,u,v,0);print "wait 30"}
        BEGIN{print "wait 5000";brush(499,175);line(300,300,560,420,40);line(330,420,600,300,50);line(620,500,900,560,30);brush(279,253);for(j=0;j<4;j++)line(250+j*60,250+j*20,900,300+j*70,30)
        printf "wait 300\nsnap %s-mid.png\nwait 9000\nsnap %s-rest.png\nwait 800\n",o,o}'; }
for k in rub all smudge-rub smudge-all water again; do
    case $k in smudge*) F=smudges;; *) F=heavy;; esac; mkdir -p "$T/$k"; case $k in water) ;; again) rm -rf "$T/again"; mv "$T/water" "$T/again";; *) gzip -dc "$H/$F.slop.gz" > "$T/$k/autosave.slop";; esac
    awk -v s="$S" -v o="$O/erase-$k" 'function at(e,b,x,y,p){printf "%d 1 %d 0 %.1f %.1f %s\n",e,b,x*s,y*s,p}
        BEGIN{print "wait 8000"; printf "10 0 1 0 %g %g 0\n1 0 1 0 %g %g 0.5\n3 0 1 0 %g %g 0.5\nwait 700\n5 0 0 0 0 0 0 27\n6 0 0 0 0 0 0 27\nwait 500\nstat start\n",479*s,26*s,479*s,26*s,479*s,26*s
        n=48; at(1,7,300,420,.5); for(i=1;i<=n;i++){at(2,7,300+600*i/n,420+60*sin(i/5),.6); if(i==n/2)printf "stat moving\nwait 5000\nsnap %s-mid.png\nwait 300\n",o}
        at(3,7,900,420,0); printf "wait 6000\nstat rest\nsnap %s-rest.png\nwait 300\n5 0 0 8 0 0 0 90\n6 0 0 8 0 0 0 90\nwait 6000\nsnap %s-undo.png\nwait 800\n",o,o}' > "$T/$k.txt"; case $k in water) water $k > "$T/$k.txt";; again) printf 'wait 12000\nsnap %s-rest.png\nwait 800\n' "$O/erase-$k" > "$T/$k.txt";; esac
    case $k in *all) export DS_NORUB=1;; *) unset DS_NORUB;; esac
    DS_DATA="$T/$k" DS_SIZE=1280x800 DS_SCRIPT="$T/$k.txt" "$P" > "$O/erase-$k.txt" 2>&1 & X=$!
    i=0; while kill -0 $X 2>/dev/null; do sleep 1; i=$((i+1)); [ $i -lt 120 ] || { kill -9 $X; echo "it hung"; tail -20 "$O/erase-$k.txt"; exit 1; }; done; wait $X || { echo "ended wrong"; tail -40 "$O/erase-$k.txt"; exit 1; }
    grep "BENCH moving" "$O/erase-$k.txt" | sed "s/^/$k: /" || true
done
python3 - "$O" <<'P'
import sys,struct,zlib
def read(p):
    b=open(p,'rb').read();i=8;d=b''
    while i<len(b):
        n,t=struct.unpack('>I4s',b[i:i+8]);c=b[i+8:i+8+n];i+=n+12
        if t==b'IHDR': w,h,depth,kind=struct.unpack('>IIBB',c[:10])
        if t==b'IDAT': d+=c
    k={2:3,6:4}[kind]*(depth//8);d=zlib.decompress(d);r=bytearray(w*k);o=[]
    for y in range(h):
        f=d[y*(w*k+1)];l=bytearray(d[y*(w*k+1)+1:(y+1)*(w*k+1)])
        for x in range(w*k):
            a=l[x-k] if x>=k else 0;u=r[x];c=r[x-k] if x>=k else 0;p=a+u-c
            l[x]=l[x]+(0,a,u,(a+u)//2,min((abs(p-a),0,a),(abs(p-u),1,u),(abs(p-c),2,c))[2])[f]&255
        r=l;o.append(l)
    return o
bad=0;was={}
for of in('','smudge-'):
  for k in('mid','rest','undo'):
    a,b=(read(f'{sys.argv[1]}/erase-{of}{v}-{k}.png') for v in('rub','all'));was[k]=a;far=sorted((abs(p-q) for u,v in zip(a,b) if u!=v for p,q in zip(u,v)),reverse=True);n=sum(x>12 for x in far)
    print(f'{of}{k}: largest difference {far[0] if far else 0}, values over 12: {n}');bad|=n>400 and of+k!='smudge-mid'
  if was['mid']==was['undo']: print('nothing was rubbed out');bad=1
# Of the page alone: the buttons differ, for what was done can be undone.
a,b=([l[len(l)//8:len(l)*7//8] for l in q[len(q)//7:len(q)*13//14]] for q in(read(f'{sys.argv[1]}/erase-{v}-rest.png') for v in('water','again')))
far=[abs(p-q) for u,v in zip(a,b) if u!=v for p,q in zip(u,v)];n=sum(x>12 for x in far);print(f'water: largest difference {max(far,default=0)}, values over 12: {n}');bad|=n>400
sys.exit(bad)
P
