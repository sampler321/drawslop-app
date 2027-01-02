#!/usr/bin/env python3
"""live_try.py PROGRAM FOLDER [BRUSH…] : while the pen is down only what is new of a stroke is painted. Each brush draws the same stroke twice, once like that and once with everything painted anew for every
picture (DS_PAINTALL), both in the way of a tablet (DS_SOFT) and in the way of a PC. Pictures taken on the way and at the end have to be the same. Also says how many dots each took.
`fast smudge` is a test of its own: a smudge drawn so fast that the app gets only a few points of it. With the pen at rest it has to look as it does once it is lifted.
`changed smudge`: one that gets another width, under other paint; see changed()."""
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

def fast(a):
    program, folder, _, soft = a; where = f'{folder}/fast-smudge-{"tablet" if soft else "pc"}'; o = ['wait 1500']; p = o.append
    def tap(x, y): p(f'10 0 1 0 {x} {y} 0\n1 0 1 0 {x} {y} .5\n3 0 1 0 {x} {y} .5\nwait 600')
    # Bars of paint, then across them with a marker.
    tap(387, 26); tap(200, 279); tap(520, 165); p('5 0 0 0 0 0 0 27\n6 0 0 0 0 0 0 27\nwait 500')
    for _ in range(28): p('5 0 0 0 0 0 0 221\n6 0 0 0 0 0 0 221\nwait 8')
    for x in range(160, 1150, 140): p(f'1 1 7 0 {x} 200 .8\n2 1 7 0 {x} 400 .8\n2 1 7 0 {x} 700 .8\n3 1 7 0 {x} 700 0\nwait 500')
    tap(433, 26); tap(433, 26); tap(200, 453); tap(480, 160)
    p(f'1 1 7 0 110 560 .5\n2 1 7 0 640 565 .7\n2 1 7 0 1170 570 .7\nwait 3000\nsnap {where}/rest.png\n3 1 7 0 1170 570 0\n10 1 7 0 1170 570 0\nwait 2500\nsnap {where}/lifted.png\nwait 300')
    os.makedirs(where + '/d', exist_ok=True); open(where + '/s', 'w').write('\n'.join(o) + '\n')
    e = {**os.environ, 'HOME': where, 'DS_DATA': where + '/d', 'DS_SIZE': '1280x900x1', 'DS_SCRIPT': where + '/s', 'LIBGL_ALWAYS_SOFTWARE': '1', **({'DS_SOFT': '1'} if soft else {})}
    subprocess.run([program], env=e, capture_output=True, timeout=240)
    try: x, y = (Image.open(f'{where}/{v}.png').convert('RGB').crop((72, 110, 930, 840)) for v in ('rest', 'lifted'))
    except OSError: return 'fast smudge: WRONG, a picture is missing', False
    # The last stretch is left out: smoothing keeps the line a little behind the pen until that lifts. Bars with paper between them, or there is nothing to see of it.
    line = [v > 128 for v in y.convert('L').crop((60, 150, 850, 151)).getdata()]; bars = sum(a != b for a, b in zip(line, line[1:]))
    if bars < 8: return f'fast smudge: WRONG, only {bars} edges of bars', False
    n = sum(ImageChops.difference(x, y).convert('L').histogram()[16:])
    return f'fast smudge, {"tablet" if soft else "PC"}: {n} dots change when the pen lifts' + (': WRONG' if n > 300 else ''), n <= 300

def changed(a):
    """A smudge under other smudges and other paint gets another width, a pull in many steps. Only what lies around it is painted: what is there then has to be what is there when the drawing is opened again."""
    program, folder, _, soft = a; where = f'{folder}/changed-smudge-{"tablet" if soft else "pc"}'; o = ['wait 1500']; p = o.append
    def tap(x, y): p(f'10 0 1 0 {x} {y} 0\n1 0 1 0 {x} {y} .5\n3 0 1 0 {x} {y} .5\nwait 500')
    def key(k, wait=300): p(f'5 0 0 0 0 0 0 {k}\n6 0 0 0 0 0 0 {k}\nwait {wait}')
    def line(x, y, u, v, wait=900):
        p(f'1 1 7 0 {x} {y} .8')
        for i in range(1, 15): p(f'2 1 7 0 {x + (u - x) * i / 14:.1f} {y + (v - y) * i / 14 + 8 * sin(i):.1f} .8\nwait 8')
        p(f'3 1 7 0 {u} {v} 0\nwait {wait}')
    tap(387, 26); tap(200, 279); tap(520, 165); key(27)
    for _ in range(28): key(221, 8)
    for x in range(160, 1150, 140): line(x, 180, x, 740, 200)
    tap(433, 26)
    for y in (300, 330, 420, 600): line(130, y, 1120, y + 30)
    line(300, 200, 340, 720); tap(387, 26); line(120, 520, 1120, 360, 500)
    key(87); tap(630, 315); p('wait 1500'); p('1 0 1 0 630 315 .5')
    for i in range(1, 41): p(f'2 0 1 0 630 {315 + i * 1.5:.1f} .5\nwait 16')
    p(f'wait 200\nsnap {where}/held.png\n3 0 1 0 630 375 .5\nwait 2500'); key(27); key(27); key(66); p(f'10 0 0 0 640 880 0\nwait 3000\nsnap {where}/screen.png\nwait 800')
    os.makedirs(where + '/d', exist_ok=True); open(where + '/s', 'w').write('\n'.join(o) + '\n'); open(where + '/s2', 'w').write(f'wait 2500\n10 0 0 0 640 880 0\nwait 3000\nsnap {where}/opened.png\nwait 500\n')
    for k in ('s', 's2'):
        e = {**os.environ, 'HOME': where, 'DS_DATA': where + '/d', 'DS_SIZE': '1280x900x1', 'DS_SCRIPT': f'{where}/{k}', 'LIBGL_ALWAYS_SOFTWARE': '1', **({'DS_SOFT': '1', 'DS_SLOW': '3'} if soft else {})}
        with open(f'{where}/{k}.log', 'w') as log:
            try: subprocess.run([program], env=e, stdout=log, stderr=subprocess.STDOUT, timeout=900)
            except subprocess.TimeoutExpired: return f'changed smudge, {"tablet" if soft else "PC"}: WRONG, not done after 900 s', False
    try: x, y = (Image.open(f'{where}/{v}.png').convert('RGB').crop((95, 110, 1200, 845)) for v in ('screen', 'opened'))
    except OSError: return 'changed smudge: WRONG, a picture is missing', False
    n = sum(ImageChops.difference(x, y).convert('L').histogram()[6:])
    return f'changed smudge, {"tablet" if soft else "PC"}: {n} dots are other ones when it is opened again' + (': WRONG' if n > 30 else ''), n <= 30

if __name__ == '__main__':
    program, folder = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
    good = True
    with ThreadPoolExecutor(int(os.environ.get('JOBS', '4'))) as pool:
        for said, ok in pool.map(lambda a: {'fast smudge': fast, 'changed smudge': changed}.get(a[2], one)(a), [(program, folder, n, s) for n in sys.argv[3:] or [*BRUSHES, 'fast smudge', 'changed smudge'] for s in (True, False)]): print(said, flush=True); good &= ok
    sys.exit(not good)
