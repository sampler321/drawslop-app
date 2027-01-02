#!/bin/sh
# zoom_out_smoke.sh PROGRAM : one draws something close up and zooms out at once. While the fingers are still down all of the page has to be there, also when the screen got another scale
# since the page was last seen whole (it was white all around then), and on a slow chip. Paint is looked for in the four corners of the page, far from what was close up.
set -eu
P=$(realpath "$1"); T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; mkdir "$T/d"
python3 - "$T" <<'E2'
import sys
T=sys.argv[1];o=[]
def key(k,f=0):o.extend([f'5 0 0 {f} 0 0 0 {k}',f'6 0 0 0 0 0 0 {k}','wait 300'])
def line(a,b,c,d,z):
    o.append(f'1 0 1 0 {a*z} {b*z} .6')
    for i in range(1,13):o.append(f'2 0 1 0 {(a+(c-a)*i/12)*z} {(b+(d-b)*i/12)*z} .8')
    o.extend([f'3 0 1 0 {c*z} {d*z} .6','wait 200'])
def two(a,b,z,snap=''):
    for i in(1,2):o.append(f'1 2 {i} 0 {(600+(a if i==2 else -a))*z} {400*z} .5')
    for k in range(1,9):
        r=a+(b-a)*k/8
        for i in(1,2):o.append(f'2 2 {i} 0 {(600+(r if i==2 else -r))*z} {400*z} .5')
        o.append('wait 16')
    if snap:o.append(f'snap {T}/{snap}.png')
    for i in(1,2):o.append(f'3 2 {i} 0 {(600+(b if i==2 else -b))*z} {400*z} 0')
    o.append('wait 700')
o.append('wait 1500')
for y in(150,170,650,670):line(150,y,350,y,2);line(850,y,1050,y,2)
o+=['wait 3000','size 1200 800 1','wait 2500'];key(48,8);o.append('wait 1500')
two(40,400,1);line(500,350,700,450,1);two(400,40,1,'held');o.append('wait 3000');o.append(f'snap {T}/rest.png');o.append('wait 300')
open(T+'/s','w').write('\n'.join(o)+'\n')
E2
HOME="$T" DS_DATA="$T/d" DS_SIZE=2400x1600x2 DS_SCRIPT="$T/s" DS_SLOW=3 LIBGL_ALWAYS_SOFTWARE=1 timeout 120 "$P" > "$T/log" 2>&1 || { tail -20 "$T/log"; echo "it ended wrong"; exit 1; }
[ -z "${PICS:-}" ] || cp "$T/held.png" "$T/rest.png" "$PICS/"
python3 - "$T" <<'E2'
import sys,zlib,struct
def png(p):
    b=open(p,'rb').read();i=8;z=b''
    while i<len(b):
        n,t=struct.unpack('>I4s',b[i:i+8]);q=b[i+8:i+8+n];i+=12+n
        if t==b'IHDR':w,h,d,c=struct.unpack('>IIBB',q[:10])
        if t==b'IDAT':z+=q
    k={2:3,6:4}[c];r=zlib.decompress(z);s=w*k;o=[];u=bytearray(s)
    for y in range(h):
        f=r[y*(s+1)];l=bytearray(r[y*(s+1)+1:(y+1)*(s+1)])
        for x in range(s):
            a=l[x-k] if x>=k else 0;e=u[x-k] if x>=k else 0;v=u[x]
            if f==1:g=a
            elif f==2:g=v
            elif f==3:g=(a+v)//2
            elif f==4:
                m=a+v-e;j=(abs(m-a),abs(m-v),abs(m-e));g=(a,v,e)[j.index(min(j))]
            else:g=0
            l[x]=(l[x]+g)&255
        o.append(l);u=l
    return w,h,k,o
def dark(p):
    w,h,k,o=png(p);n={}
    for y in range(100,h-60):
        for x in range(80,w-90):
            if x%2==0 and max(o[y][x*k:x*k+3])<150 and min(o[y][j*k] for j in(x-12,x+12))>-1:
                white=sum(o[j][x*k]>235 for j in(y-9,y+9))
                if white==2:q=(x>w//2-40,y>h//2);n[q]=n.get(q,0)+1
    return n
a,b=[dark(sys.argv[1]+f'/{n}.png') for n in('held','rest')];print('held',a,'rest',b)
if len(b)<4:sys.exit('the test itself: no paint in all four corners at rest')
bad=[q for q in b if a.get(q,0)<b[q]*.4]
if bad:sys.exit(f'while the fingers are down paint is missing in {len(bad)} of the 4 corners')
E2
echo "zooming out right after drawing: all of the page is there"
