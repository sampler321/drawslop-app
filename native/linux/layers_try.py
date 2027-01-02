#!/usr/bin/env python3
"""layers_try.py PROGRAM FOLDER : a drawing of fifty layers, every stroke one of its own, some of them blended or clipped. Somebody paints, rubs out, smudges, takes it back, zooms and paints again in the middle
of them. Three times: as it is, with everything painted anew for every picture (DS_PAINTALL), and with every layer as large as the window (DS_NOFIT). What is seen has to be the same, the work and the memory
have to be less. In the way of a PC and in that of a tablet (DS_SOFT)."""
import gzip, json, os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from math import sin
from PIL import Image, ImageChops
HERE = os.path.dirname(os.path.abspath(__file__)); SNAPS = ['paint-', 'paint', 'erase-', 'erase', 'smudge-', 'smudge', 'undo', 'zoom', 'close-', 'close', 'out']

def drawing(path):
    d = json.loads(gzip.open(HERE + '/../speed/heavy.slop.gz').read()); first = d['doc']['layers'][0]; n = min(50, len(d['shapes']))
    d['doc']['layers'] = [{**first, 'name': f'Layer {i + 1}', 'tex': i, 'items': [i], 'blend': 3 if i % 13 == 12 else 0, 'clip': i % 17 == 16, 'visible': i != 21, 'opacity': .6 if i == 30 else 1.} for i in range(n)]
    d['here']['layer'] = 30; json.dump(d, open(path, 'w'))

def script(w):
    o = ['wait 1500', 'stat opened']; p = o.append
    def key(k, f=0): p(f'5 0 0 {f} 0 0 0 {k}\n6 0 0 {f} 0 0 0 {k}\nwait 60')
    def snap(n): p(f'snap {w}/{n}.png')
    def stroke(k, y, n):
        key(k); p(f'1 1 7 0 380 {y} .4')
        for i in range(1, 41):
            p(f'2 1 7 0 {380 + i * 12} {y + 50 * sin(i / 5):.1f} {.5 + .3 * sin(i / 13):.2f}')
            if i == 24: p('wait 8'); snap(n + '-')
        p(f'3 1 7 0 860 {y + 50 * sin(8):.1f} 0\nwait 900'); p('stat ' + n); snap(n)
    def fingers(z):
        for i in range(14):
            k = 1 + (z - 1) * min(i, 12) / 12
            for q in (1, 2): p(f'{1 if i == 0 else 3 if i == 13 else 2} 2 {q} 0 {640 + (q * 2 - 3) * 120 * k:.2f} 450 .5')
        p('wait 1500')
    stroke(66, 400, 'paint'); stroke(69, 410, 'erase'); stroke(83, 430, 'smudge')
    for _ in range(2): key(90, 8)
    p('wait 600'); p('stat undo'); snap('undo'); fingers(1.8); p('stat zoom'); snap('zoom'); stroke(66, 380, 'close'); fingers(.5); snap('out'); p('wait 300'); return '\n'.join(o) + '\n'

def play(program, w, **env):
    os.makedirs(w + '/d', exist_ok=True); drawing(w + '/d/autosave.slop'); open(w + '/s', 'w').write(script(w))
    r = subprocess.run([program], env={**os.environ, 'HOME': w, 'DS_DATA': w + '/d', 'DS_SIZE': '1280x900x1', 'DS_SCRIPT': w + '/s', 'LIBGL_ALWAYS_SOFTWARE': '1', **env}, capture_output=True, text=True, timeout=400); log = r.stdout + r.stderr; open(w + '/log.txt', 'w').write(log)
    return {m[1]: (int(m[2]), int(m[3])) for m in re.finditer(r'WORK (\S+): (\d+)M dots .*?held (\d+) MB', log)}

if __name__ == '__main__':
    program, folder = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]); bad = 0
    ways = [(way, kind, {**({'DS_SOFT': '1'} if way == 'tablet' else {}), **env}) for way in ('pc', 'tablet') for kind, env in (('now', {}), ('all', {'DS_PAINTALL': '1', 'DS_NOKEPT': '1'}), ('whole', {'DS_NOFIT': '1'}))]
    with ThreadPoolExecutor(int(os.environ.get('JOBS', '3'))) as pool: got = dict(zip([w[:2] for w in ways], pool.map(lambda a: play(program, f'{folder}/{a[0]}-{a[1]}', **a[2]), ways)))
    for way in ('pc', 'tablet'):
        now, all_, whole = (got[way, k] for k in ('now', 'all', 'whole'))
        for k in now: print(f'{way}, {k}: {now[k][0]}M dots, {all_.get(k, (0, 0))[0]}M when all is painted; {now[k][1]} MB, {whole.get(k, (0, 0))[1]} MB with layers as large as the window')
        for other in ('all', 'whole'):
            for n in SNAPS:
                try: x, y = (Image.open(f'{folder}/{way}-{k}/{n}.png').convert('RGB').crop((72, 60, 1220, 890)) for k in ('now', other))
                except OSError: print(f'WRONG {way}: {n} is missing'); bad += 1; continue
                a, b, c = ImageChops.difference(x, y).split(); q = sum(ImageChops.lighter(ImageChops.lighter(a, b), c).histogram()[5:])
                # A few single dots may come out another way at a rim: a chip rounds the corners of a line by where they lie in the picture.
                if q > 30: print(f'WRONG {way}, {n}: {q} dots are not as with {other}'); bad += 1
        for k in ('paint', 'erase'):
            if k not in now or now[k][0] * 2 > all_[k][0]: print(f'WRONG {way}: {k} takes too much'); bad += 1
        if 'zoom' not in now or now['zoom'][1] > whole['zoom'][1] * .8: print(f'WRONG {way}: the layers take as much memory as ever'); bad += 1
    sys.exit(bad > 0)
