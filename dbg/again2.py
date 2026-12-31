"""again.py PROGRAM SCRIPT FOLDER : the same session a few times, as it is and with parts switched off; where the screen differs from the drawing opened again"""
import os,shutil,subprocess,sys,tempfile
from PIL import Image,ImageChops
P,S,F=sys.argv[1:4];os.makedirs(F,exist_ok=True);s=open(S).read();A=open(S.replace('-screen','-again')).read()
def run(T,n,script,more):
    open(T+'/s','w').write('\n'.join(l if not l.startswith('snap ') else f'snap {F}/{n}'+('-anew' if 'ANEW' in l else '')+'.png' for l in script.split('\n')))
    env=dict(os.environ,HOME=T,DS_DATA=T+'/d',DS_SIZE='1280x800',DS_SCRIPT=T+'/s',DS_DIALOG=T+'/place.svg',**more)
    subprocess.run([P],env=env,stdout=open(f'{F}/{n}.log','w'),stderr=subprocess.STDOUT,timeout=400)
def pic(n): return Image.open(f'{F}/{n}.png').convert('RGB').crop((160,112,1140,744))
first=None
for n,more in [(f'{k}{i}',e) for i in range(int(os.environ.get('MANY',10))) for k,e in (('new',{}),('old',{'DS_NORUB':'1'}))]:
    T=tempfile.mkdtemp();os.mkdir(T+'/d');shutil.copy('dbg/place.svg',T);run(T,n,s+'anew\n10 0 1 0 1274 794 0\nwait 300\n10 0 1 0 1275 795 0\nwait 9000\nsnap ANEW\nwait 1500\n',dict(more,DS_COUNT='1'));shutil.copy(T+'/d/autosave.slop',f'{F}/{n}.slop');run(T,n+'-again',A,{})
    a,b=pic(n),pic(n+'-again');first=first or b
    for w,x,y in (('screen/again',a,b),('screen/anew',a,pic(n+'-anew'))):
        d=ImageChops.difference(x,y).convert('L');print(n,w,sum(d.histogram()[9:]),d.point(lambda v:255 if v>8 else 0).getbbox(),flush=True)
    print(''.join('  '+l for l in open(f'{F}/{n}.log') if l.startswith(('STAT long','GAPS long','STAT after','GAPS after'))),flush=True)
