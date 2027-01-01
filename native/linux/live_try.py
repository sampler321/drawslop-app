#!/usr/bin/env python3
"""live_try.py PROGRAM FOLDER [BRUSH…] : while the pen is down only what is new of a stroke is painted. Each brush draws the same stroke twice, once like that and once with everything painted anew for every
picture (DS_PAINTALL), both in the way of a tablet (DS_SOFT) and in the way of a PC. Pictures taken on the way and at the end have to be the same. Also says how many dots each took."""
import os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from math import cos, sin
from PIL import Image, ImageChops
BRUSHES = {'round': (1, 0, 30), 'pencil': (2, 1, 36), 'charcoal': (3, 1, 24), 'ink': (4, 3, 26), 'marker': (5, 1, 26), 'watercolour': (6, 2, 16), 'spray': (10, 0, 14), 'blender': (9, 0, 18), 'live water': (0, 2, 8), 'live oil': (0, 5, 10), 'live third': (0, 4, 10), 'spatter': (10, 2, 14)}

def script(name, where):
    kind, item, larger = BRUSHES[name]; o = ['wait 1500']; p = o.append
    def tap(x, y): p(f'10 0 1 0 {x} {y} 0\n1 0 1 0 {x} {y} .5\n3 0 1 0 {x} {y} .5\nwait 600')
    def key(k, wait): p(f'5 0 0 0 0 0 0 {k}\n6 0 0 0 0 0 0 {k}\nwait {wait}')
    tap(387, 26); tap(200, 235 + kind * 44); tap(520, 165 + item * 78); key(27, 500)
    for _ in range(larger): key(221, 8)
    def at(i): return f'{250 + 380 * (1 - cos(i / 12)):.1f} {250 + 5 * i + 60 * sin(i / 9):.1f}'
    p('stat before'); p(f'10 1 1 0 {at(0)} 0\n1 1 7 0 {at(0)} .5\nwait 8')
    for i in range(1, 71):
        p(f'2 1 7 0 {at(i)} {.55 + .3 * sin(i / 17):.2f}\nwait 8')
        if i in (34, 62): p(f'snap {where}/{i}.png')
    p(f'3 1 7 0 {at(70)} 0'); p('stat stroke'); p('wait 1500'); p(f'snap {where}/end.png'); p('wait 300')
    return '\n'.join(o) + '\n'

def play(program, name, where, **env):
    os.makedirs(where + '/d', exist_ok=True); open(where + '/s', 'w').write(script(name, where))
    e = {**os.environ, 'HOME': where, 'DS_DATA': where + '/d', 'DS_SIZE': '1280x900x1', 'DS_SCRIPT': where + '/s', 'LIBGL_ALWAYS_SOFTWARE': '1', 'LP_NUM_THREADS': '1', **env}
    r = subprocess.run([program], env=e, capture_output=True, text=True, timeout=240); log = r.stdout + r.stderr
    found = re.search(r'dots while drawing stroke, K a picture \(most\): all (\d+)', log)
    return found.group(1) if found else 'no count'

def one(a):
    program, folder, name, soft = a; way = {'DS_SOFT': '1'} if soft else {}; w = f'{folder}/{name.replace(" ", "-")}-{"tablet" if soft else "pc"}'
    new, old = play(program, name, w + '/new', **way), play(program, name, w + '/all', DS_PAINTALL='1', DS_NOKEPT='1', **way); wrong = []
    for k in ('34', '62', 'end'):
        try: x, y = (Image.open(f'{w}/{v}/{k}.png').convert('RGB').crop((72, 60, 1220, 890)) for v in ('new', 'all'))
        except OSError: wrong.append(k + ' is missing'); continue
        n = sum(ImageChops.difference(x, y).convert('L').histogram()[5:])
        # While the pen is down a few single dots may differ at the rim, where two triangles meet or a box ends. Once it is lifted nothing may.
        if n > (0 if k == 'end' else 30): wrong.append(f'{n} dots differ at {k}')
    return f'{name}, {"tablet" if soft else "PC"}: {new} K dots a picture, {old} K when all is painted' + (': WRONG, ' + ', '.join(wrong) if wrong else ''), not wrong

if __name__ == '__main__':
    program, folder = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
    good = True
    with ThreadPoolExecutor(int(os.environ.get('JOBS', '4'))) as pool:
        for said, ok in pool.map(one, [(program, folder, n, s) for n in sys.argv[3:] or BRUSHES for s in (True, False)]): print(said, flush=True); good &= ok
    sys.exit(not good)
