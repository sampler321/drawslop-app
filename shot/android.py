"""android.py IN OUT WxHxS : a script for the other systems as Android takes it: that counts places in a view 2224 wide"""
import sys
i,o,z=sys.argv[1:];w,h,s=z.split('x');k=2224/float(w);L=[f'size {w} {h} {s}','wait 1500']
for l in open(i):
    p=l.split()
    if len(p)>=7 and p[0].isdigit():
        p[4]=f'{float(p[4])*k:.2f}';p[5]=f'{float(p[5])*k:.2f}';l=' '.join(p)+'\n'
    L.append(l.rstrip('\n'))
open(o,'w').write('\n'.join(L)+'\n')
