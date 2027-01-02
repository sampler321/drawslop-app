#!/usr/bin/env python3
"""mixes_try.py PROGRAM FOLDER : a drawing with smudges in many places, some of them over each other. It is opened as it is, and with the smudges worked out one after the other (DS_ONEMIX): the picture has to be
the same to the dot, and the chip has to be waited for much less. Somebody draws on the lower layer while
those of the upper one are still worked out: opened again it has to look the same. Then somebody draws a line and keeps the pen over the glass: nothing may be painted ahead until it is gone."""
import gzip, json, os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from PIL import Image, ImageChops
HERE = os.path.dirname(os.path.abspath(__file__)); COLS, ROWS = 4, 3

def drawing(path):
    d = json.loads(gzip.open(HERE + '/../speed/heavy.slop.gz').read()); first = d['doc']['layers'][0]; art = d['doc'].get('art') or d['art']
    kinds = {m: [s for s in d['shapes'] if s['stroke'] and s['brush']['mode'] == m and len(s['paths'][0]['a']) > 5] for m in (0, 1, 4)}; shapes, layers = [], []
    def put(s, x, y):
        s = json.loads(json.dumps(s)); p = s['paths'][0]; p['a'] = p['a'][:8]; s['paths'] = [p]; s['lie'] = [1., 0., 0., 1., 0., 0., 1.]; s['brush']['size'] = min(s['brush']['size'], 60.)
        cx, cy = (sum(a['p'][k] for a in p['a']) / len(p['a']) for k in 'xy')
        for a in p['a']:
            for q in 'pio': a[q] = {'x': (a[q]['x'] - cx) * .5 + x, 'y': (a[q]['y'] - cy) * .5 + y}
        shapes.append(s); return len(shapes) - 1
    for l in range(2):
        items = []
        for i in range(COLS * ROWS):
            x, y = 250 + i % COLS * 480 + l * 90, 250 + i // COLS * 480 + l * 70
            for m, dx in ((0, 0), (0, 20), (1, -20)): items.append(put(kinds[m][(i + l + dx) % len(kinds[m])], x + dx, y + dx / 2))
        for i in [*range(COLS * ROWS), 0, 5]: items.append(put(kinds[4][i % len(kinds[4])], 250 + i % COLS * 480 + l * 90, 250 + i // COLS * 480 + l * 70))
        layers.append({**first, 'name': f'Layer {l + 1}', 'tex': l, 'items': items, 'blend': 0, 'clip': False, 'visible': True, 'opacity': 1.})
    d['shapes'] = shapes; d['doc']['layers'] = layers; d['here']['layer'] = 0; json.dump(d, open(path, 'w'))

def script(w, pen):
    o = ['wait 300', 'stat opened', f'snap {w}/open.png', 'wait 100']
    if pen:
        o += ['5 0 0 0 0 0 0 66', '6 0 0 0 0 0 0 66', 'wait 60', '1 1 7 0 500 400 .5', *(f'2 1 7 0 {500 + i * 30} 420 .6' for i in range(1, 9)), '3 1 7 0 740 420 0', 'wait 60', 'stat line']
        for i in range(260): o += [f'10 1 7 0 {500 + i} 500 0', 'wait 120']
        o += ['stat near', '14 1 7 0 0 0 0', 'wait 60000', 'stat away']
    return '\n'.join(o) + '\n'

def early(w):
    """Lines on the lower layer, before the smudges are known; then all of them wider and back again, a few times."""
    o = ['wait 80', '5 0 0 0 0 0 0 66', '6 0 0 0 0 0 0 66']
    for i in range(12): o += ['wait 24', f'1 1 7 0 {300 + i * 50} 820 .5', f'2 1 7 0 {310 + i * 50} 830 .6', f'2 1 7 0 {320 + i * 50} 825 .6', f'3 1 7 0 {330 + i * 50} 830 0']
    for i in range(5): o += ['5 0 0 0 0 0 0 86', '6 0 0 0 0 0 0 86', 'wait 16', '5 0 0 8 0 0 0 65', '6 0 0 8 0 0 0 65', 'wait 24', '10 0 1 0 30 309 0', '1 0 1 0 30 309 .5', *(f'2 0 1 0 30 {309 - k * 6} .5' for k in range(1, 6)), '3 0 1 0 30 279 .5', 'wait 32'] + ([f'snap {w}/mid.png'] if i == 1 else []) + ['5 0 0 8 0 0 0 90', '6 0 0 8 0 0 0 90', 'wait 40', '5 0 0 0 0 0 0 27', '6 0 0 0 0 0 0 27']
    o += ['5 0 0 0 0 0 0 66', '6 0 0 0 0 0 0 66']
    return o
def quick(w):
    """Smudges right after each other, each somewhere else: one is not done yet when the next one comes."""
    o = ['wait 20000', '5 0 0 0 0 0 0 83', '6 0 0 0 0 0 0 83', 'wait 60']
    for a, b in ((230, 200), (620, 640)), ((900, 640), (420, 250)), ((180, 480), (980, 440)), ((700, 180), (860, 700)), ((1000, 300), (300, 660)), ((250, 700), (700, 320)):
        o += [f'1 1 7 0 {a[0]} {a[1]} .5', *(f'2 1 7 0 {a[0] + (b[0] - a[0]) * i / 24:.1f} {a[1] + (b[1] - a[1]) * i / 24:.1f} .7' for i in range(1, 24)), f'3 1 7 0 {b[0]} {b[1]} 0', 'wait 8']
    return o
def rubbed(w):
    """The eraser that takes whole strokes, through lines that lie under smudges: what goes has to go everywhere, not only where the eraser was."""
    o = ['wait 20000']
    for a, b in ((300, 330), (330, 300)), ((520, 330), (560, 300)), ((730, 360), (790, 320)), ((950, 480), (990, 530)), ((300, 690), (340, 740)), ((600, 690), (640, 660)):
        o += ['99 0 0 0 0 0 0 3050000050', 'wait 60', f'1 1 7 0 {a[0]} {a[1]} .5', *(f'2 1 7 0 {a[0] + (b[0] - a[0]) * i / 9:.1f} {a[1] + (b[1] - a[1]) * i / 9:.1f} .7' for i in range(1, 9)), f'3 1 7 0 {b[0]} {b[1]} 0', 'wait 600']
    return o + ['5 0 0 0 0 0 0 66', '6 0 0 0 0 0 0 66', 'wait 4000']
def reopened(program, w, what, **env):
    """How many dots are not the same when the drawing is opened again."""
    os.makedirs(w + '/d', exist_ok=True); drawing(w + '/d/autosave.slop'); o = what(w)
    for n, s in ('first', o + ['wait 20000', f'snap {w}/first.png', 'wait 3000']), ('again', ['wait 1500', f'snap {w}/again.png', 'wait 100']):
        open(w + '/s', 'w').write('\n'.join(s) + '\n')
        r = subprocess.run([program], env={**os.environ, 'HOME': w, 'DS_DATA': w + '/d', 'DS_SIZE': '1280x900x1', 'DS_SCRIPT': w + '/s', 'LIBGL_ALWAYS_SOFTWARE': '1', **env, **({'DS_EARLY': '1'} if n == 'first' and what is early else {})}, capture_output=True, text=True, timeout=400); open(f'{w}/{n}.txt', 'w').write(r.stdout + r.stderr)
    a, b = (Image.open(f'{w}/{n}.png').convert('RGB').crop((72, 60, 1220, 890)) for n in ('first', 'again')); return sum(ImageChops.difference(a, b).convert('L').histogram()[9:])

def play(program, w, **env):
    os.makedirs(w + '/d', exist_ok=True); drawing(w + '/d/autosave.slop'); open(w + '/s', 'w').write(script(w, 'DS_AHEAD' in env))
    r = subprocess.run([program], env={**os.environ, 'HOME': w, 'DS_DATA': w + '/d', 'DS_SIZE': '1280x900x1', 'DS_SCRIPT': w + '/s', 'LIBGL_ALWAYS_SOFTWARE': '1', **env}, capture_output=True, text=True, timeout=400); log = r.stdout + r.stderr; open(w + '/log.txt', 'w').write(log)
    return {m[1]: tuple(map(int, m.groups()[1:])) for m in re.finditer(r'WORK (\S+): (\d+)M dots .*?, (\d+) layers;.*?(\d+) steps of smudging, (\d+) waits', log)}

if __name__ == '__main__':
    program, folder = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]); bad = 0
    ways = [(way + '-' + kind, {**({'DS_SOFT': '1'} if way == 'tablet' else {}), **env}) for way in ('pc', 'tablet') for kind, env in (('now', {}), ('one', {'DS_ONEMIX': '1'}), ('late', {'DS_LATEMIX': '1', 'DS_SLOW': '2'}))] + [('pen', {'DS_SOFT': '1', 'DS_AHEAD': '1'})]
    with ThreadPoolExecutor(int(os.environ.get('JOBS', '3'))) as pool: got = dict(zip([w[0] for w in ways], pool.map(lambda a: play(program, f'{folder}/{a[0]}', **a[1]), ways)))
    for way in ('pc', 'tablet'):
        try:
            now, one = (got[f'{way}-{k}']['opened'] for k in ('now', 'one')); a, b = (Image.open(f'{folder}/{way}-{k}/open.png').convert('RGB') for k in ('now', 'one'))
        except (KeyError, OSError) as e: print(f'WRONG {way}: {e} is missing'); bad += 1; continue
        print(f'{way}: {now[2]} steps of smudging in {now[3]} waits, {one[3]} one after the other; {now[0]}M dots, {one[0]}M')
        if ImageChops.difference(a, b).getbbox(): print(f'WRONG {way}: the picture is not the same'); bad += 1
        # One is begun alone, and others come beside it later: it goes on where it was.
        late = got[f'{way}-late'].get('opened'); c = Image.open(f'{folder}/{way}-late/open.png').convert('RGB') if late else a; q = sum(ImageChops.difference(c, b).convert('L').histogram()[5:]); print(f'{way}, begun alone: {late and late[3]} waits, {q} dots are not the same')
        if not late or late[3] >= one[3] or q: print(f'WRONG {way}: a smudge that was begun alone does not go on with others beside it'); bad += 1
        if not one[2] or now[3] * 3 > one[3] * 2: print(f'WRONG {way}: the chip is waited for too often'); bad += 1
    with ThreadPoolExecutor(int(os.environ.get('JOBS', '3'))) as pool:
        again = {(way, what): pool.submit(reopened, program, f'{folder}/{way}-{what.__name__}', what, DS_SLOW=slow, **env) for way, env in (('pc', {}), ('tablet', {'DS_SOFT': '1'})) for what, slow in ((early, '1'), (quick, '3'), (rubbed, '3'))}
    for (way, what), q in again.items():
        try: q = q.result()
        except OSError as e: q = f'{e} is missing:'
        print(f'{way}, {"smudges right after each other" if what is quick else "lines rubbed out beside smudges" if what is rubbed else "lines under smudges that are not known yet, and those wider and back"}: {q} dots are not the same when it is opened again')
        if q: print(f'WRONG {way}: what is on the screen is not what is in the drawing'); bad += 1
    pen = got['pen']; print('pen:', pen)
    if 'away' not in pen or pen['near'][1]: print('WRONG pen: something was painted ahead while the pen was near'); bad += 1
    elif not pen['away'][1]: print('WRONG pen: nothing was painted ahead after it went'); bad += 1
    sys.exit(bad > 0)
