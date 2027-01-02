#!/usr/bin/env python3
"""long_try.py endure PROGRAM FOLDER SESSIONS [SEED] : one app that stays open for hours of work: sessions of the robots (random_try.py) one after the other, a new drawing each. After every sixth the same small
drawing is made again and measured, and then an empty page: memory, the pictures and buffers on the chip, open files, threads, what lies on the disk and the time a picture takes may not grow.
long_try.py huge PROGRAM FOLDER [LAYERS STROKES SMUDGES POOLS PAGE PHOTO_MB] : one very large drawing is opened, painted in, undone, zoomed, saved, sent out as every kind of file and opened again. How long each
took and what memory it needed comes to FOLDER/table.txt. LEFT=MB: as if there were only so much memory for the app (DS_LEFT)."""
import gzip, json, math, os, random, re, shutil, subprocess, sys, tempfile, threading, time
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE); import random_try as r
WIN = sys.platform == 'win32'
N = lambda n, w=100: f'99 0 0 0 0 0 0 {r.ROBOT + n}\nwait {w}'

def watch(program, folder, script, more, limit, every=5):
    """Plays it. Gives the lines of the log with the time each came, and a list of (time, MB, files, threads, MB on the disk)."""
    T = more.pop('T'); WIN and os.path.exists(program + '.log') and os.remove(program + '.log'); open(folder + '/s.txt', 'w', newline='\n').write(script); env = dict(os.environ, HOME=T, DS_DATA=T.replace('\\', '/') + '/d', DS_SIZE='1280x800x1', DS_SCRIPT=(folder + '/s.txt').replace('\\', '/'), LIBGL_ALWAYS_SOFTWARE='1', **more)
    p = subprocess.Popen([program], env=env, stdout=subprocess.DEVNULL if WIN else subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace'); t0 = time.time(); lines, seen, done = [], [], threading.Event()
    def read():
        with open(folder + '/log.txt', 'w') as f:
            def one(l): lines.append((time.time() - t0, l.rstrip())); f.write(f'{time.time() - t0:8.1f} {l.rstrip()}\n')
            if WIN: # it writes beside itself
                g = None
                while not done.is_set() or g is None and time.time() - t0 < 60:
                    if g is None and os.path.exists(program + '.log'): g = open(program + '.log', errors='replace')
                    l = g.readline() if g else ''
                    if l: one(l)
                    else: time.sleep(.3)
                for l in g or []: one(l)
            else:
                for l in p.stdout: one(l)
    def look():
        while not done.wait(every):
            try:
                if WIN:
                    import psutil; c = psutil.Process(p.pid); cs = [c] + c.children(True); c = max(cs, key=lambda q: q.memory_info().rss); disk = sum(os.path.getsize(os.path.join(a, f)) for a, _, b in os.walk(T + '/d') for f in b) / 1048576
                    seen.append((time.time() - t0, c.memory_info().private / 1048576, c.num_handles(), c.num_threads(), disk)); continue
                v = open(f'/proc/{p.pid}/status').read(); q = lambda k: int(re.search(k + r':\s+(\d+)', v)[1]); mb = q('VmRSS') / 1024
                disk = sum(os.path.getsize(os.path.join(a, f)) for a, _, b in os.walk(T + '/d') for f in b if os.path.exists(os.path.join(a, f))) / 1048576
                seen.append((time.time() - t0, mb, len(os.listdir(f'/proc/{p.pid}/fd')), q('Threads'), disk))
            except Exception: pass # it is just ending
    a, b = threading.Thread(target=read), threading.Thread(target=look); a.start(); b.start()
    try: ended = p.wait(limit)
    except subprocess.TimeoutExpired: p.kill(); ended = 'out of time'
    done.set(); a.join(20); b.join(20); return ended, lines, seen

def endure(program, folder, many, seed):
    T = tempfile.mkdtemp(); os.mkdir(T + '/d'); import robot_gifts
    o = [N(9)] + robot_gifts.lines(random.Random(1), r.ROBOT); kinds = ['', 'wet', 'rub', 'change', 'files', 'pick', 'layers', 'SMUDGES', 'tablet']; os.environ['GIFTS'] = '1'
    def play(kind, s, steps):
        os.environ.pop('KIND', 0); os.environ.pop('SMUDGES', 0)
        if kind == 'SMUDGES': os.environ['SMUDGES'] = '1'
        elif kind: os.environ['KIND'] = kind
        return '\n'.join(l for l in r.script(s, steps).replace('wait 1500', 'wait 300', 1).split('\n') if not l.startswith('stat'))
    size = r.SIZE.split('x')
    for k in range(many + 1):
        if k % 6 == 0: o += [N(5, 300), N(7, 1500), 'stat before', play('', 777, 6), N(1, 9000), f'stat measure-{k}', N(5, 300), N(7, 9000), f'stat empty-{k}']
        if k < many: o += [N(5, 300), N(7, 300), play(kinds[k % len(kinds)], seed + k, 12), f'size {size[0]} {size[1]} {size[2]}', N(1, 6000), f'stat session-{k}']
    ended, lines, seen = watch(program, folder, '\n'.join(o) + '\nwait 500\n', {'T': T, 'DS_GLCHECK': '1'}, float(os.environ.get('LONGEST', 7200))); out = []; at = 0
    def near(t): return min(seen, key=lambda q: abs(q[0] - t)) if seen else (0,) * 5
    row = {}
    for t, l in lines:
        m = re.search(r'(WORK|CHECK|BENCH) ((?:measure|empty|session)-\d+)(.*)', l)
        z = re.search(r'((?:measure|empty|session)-\d+) (cpu|memory|layers):(.*)', l) # as Windows says it
        if z:
            q = row.setdefault(z[1], dict(t=t, took=0)); q['t'] = t; v = re.findall(r'[\d.]+', z[3])
            if z[2] == 'cpu': q['frames'], q['mean'], q['p95'] = int(v[0]), float(v[1]), float(v[3])
            elif z[2] == 'layers': q['pics'], q['held'] = int(v[0]), int(v[1])
            continue
        if not m: continue
        q = row.setdefault(m[2], dict(t=t, took=0)); q['t'] = t
        if m[1] == 'WORK': w = re.search(r'held (\d+) MB, most (\d+)', m[3]); q['held'], q['most'] = int(w[1]), int(w[2]); q['dots'] = int(re.search(r'(\d+)M dots', m[3])[1])
        elif m[1] == 'CHECK': w = re.search(r'pictures (\d+).*?buffers (\d+), (\d+) MB', m[3]); q['pics'], q['bufs'], q['bufmb'] = map(int, w.groups())
        elif ' app:' in m[3]: w = re.search(r'(\d+) frames, mean ([\d.]+), 95% ([\d.]+)', m[3]); q['frames'], q['mean'], q['p95'] = int(w[1]), float(w[2]), float(w[3])
    was = 0
    for n, q in row.items(): q['took'] = q['t'] - was; was = q['t']; q['rss'], q['files'], q['threads'], q['disk'] = near(q['t'])[1:]
    f = open(folder + '/table.txt', 'w')
    def say(s): print(s, flush=True); f.write(s + '\n')
    say('at            minute  app MB  chip MB  pictures  buffers  buffer MB  files  threads  disk MB  took s  picture ms  95%')
    for n, q in row.items(): say(f"{n:12s} {q['t'] / 60:7.1f} {q['rss']:7.0f} {q.get('held', 0):8d} {q.get('pics', 0):9d} {q.get('bufs', 0):8d} {q.get('bufmb', 0):10d} {q['files']:6d} {q['threads']:8d} {q['disk']:8.1f} {q['took']:7.0f} {q.get('mean', 0):11.2f} {q.get('p95', 0):6.1f}")
    say(f'ended: {ended} after {lines[-1][0] / 60 if lines else 0:.0f} minutes, {sum(n.startswith("session") for n in row)} sessions'); bad = 0 if ended in (0, 'out of time') else 1
    for kind in ('measure', 'empty'):
        v = [q for n, q in row.items() if n.startswith(kind) and 'held' in q][1:] # the first one warms it up
        if len(v) < 6: continue
        a, b = v[:len(v) // 3], v[-(len(v) // 3):]; mid = lambda l, k: sorted(x.get(k, 0) for x in l)[len(l) // 2]
        for k, name, much, least in (('rss', 'memory of the app, MB', 1.15, 60), ('held', 'pictures on the chip, MB', 1.1, 20), ('pics', 'pictures', 1.1, 8), ('bufs', 'buffers', 1.1, 4), ('bufmb', 'buffers, MB', 1.2, 8), ('files', 'open files', 1.1, 4), ('threads', 'threads', 1.2, 3), ('mean', 'time of a picture, ms', 1.3, .6)):
            x, y = mid(a, k), mid(b, k); w = y > x * much and y - x > least; bad |= w; say(f"{'WRONG: it grows: ' if w else ''}{kind}: {name}: {x:.1f} early, {y:.1f} late")
    os.makedirs(folder, exist_ok=True); json.dump(seen, open(folder + '/seen.json', 'w')); shutil.rmtree(T, ignore_errors=True); return bad

def drawing(path, layers, strokes, smudges, pools, page):
    """Made of the strokes of native/speed/heavy.slop.gz, laid all over a large page."""
    R = random.Random(5); d = json.loads(gzip.open(HERE + '/../speed/heavy.slop.gz').read()); first = d['doc']['layers'][0]; S = d['shapes']; of = lambda ok: [s for s in S if s['stroke'] and ok(s['brush'])]
    smears = of(lambda b: b['mode'] == 4 and b['dab'].get('tool', 0) in (1, 2)) or of(lambda b: b['mode'] == 4); plain = of(lambda b: b['mode'] in (0, 1, 7)) or S; dabs = of(lambda b: b['mode'] == 4 and not b['dab'].get('tool', 0)) or plain; shapes, at = [], [[] for _ in range(layers)]
    kinds = ['smear'] * smudges + ['pool'] * pools + ['dab'] * (strokes // 4); kinds += ['plain'] * (strokes - len(kinds)); R.shuffle(kinds); at_w = [random.Random(9).random() for _ in range(layers)]
    for k in kinds:
        s = json.loads(json.dumps(R.choice({'smear': smears, 'pool': plain, 'dab': dabs, 'plain': plain}[k]))); s['lie'] = [1., 0., 0., 1., 0., 0., 1.]; x, y, z, a = R.uniform(200, page - 200), R.uniform(200, page - 200), R.uniform(.5, 2.5), R.uniform(0, 6.28); p = s['paths'][0]; s['paths'] = [p]; p['a'] = p['a'][:12]
        cx, cy = (sum(q['p'][c] for q in p['a']) / len(p['a']) for c in 'xy'); co, si = math.cos(a) * z, math.sin(a) * z
        for q in p['a']:
            for h in 'pio': u, v = q[h]['x'] - cx, q[h]['y'] - cy; q[h] = {'x': u * co - v * si + x, 'y': u * si + v * co + y}
        s['brush']['size'] = min(200., s['brush']['size'] * R.uniform(.7, 2)); s['sc'] = dict(r=R.random(), g=R.random(), b=R.random(), a=1.)
        if k == 'pool': s['brush'] = dict(min_size=1.0, size=160.0, mode=5, at=160.0)
        at[R.randrange(layers)].append(len(shapes)); shapes.append(s)
    d['shapes'] = shapes; d['doc']['w'] = d['doc']['h'] = float(page); d['doc']['layers'] = [{**first, 'name': f'Layer {i + 1}', 'tex': i, 'items': v, 'blend': (0, 0, 0, 1, 3, 5)[i % 6], 'clip': i % 11 == 10, 'visible': True, 'opacity': 1. if i % 5 else .8} for i, v in enumerate(at)]; d['here'] = {**d.get('here', {}), 'layer': layers // 2}; json.dump(d, open(path, 'w'))

def huge(program, folder, layers=60, strokes=5000, smudges=300, pools=40, page=8192, photo=100):
    T = tempfile.mkdtemp(); K = T + '/d/kept'; os.makedirs(K); os.makedirs(T + '/d/Robot'); open(K + '/all', 'w').close(); drawing(T + '/d/autosave.slop', layers, strokes, smudges, pools, page); size = os.path.getsize(T + '/d/autosave.slop') / 1048576
    if photo:
        from PIL import Image
        n = int(math.sqrt(photo * 1048576 / 3)); Image.frombytes('RGB', (n, n), os.urandom(n * n * 3)).save(T + '/d/Robot/out.png', compress_level=1)
    o = ['wait 100', 'stat opened', N(9), N(r.KEEP + 1)]; say_ = lambda n: o.append(f'stat {n}'); snap = lambda n: o.append(f'snap {folder}/{n}.png')
    def key(k, f=0, w=200): o.append(f'5 0 0 {f} 0 0 0 {k}\n6 0 0 {f} 0 0 0 {k}\nwait {w}')
    def line(k, y): key(k); o.append('\n'.join([f'1 1 7 0 300 {y} .5'] + [f'2 1 7 0 {300 + i * 20} {y + 30 * math.sin(i / 4):.0f} .6' for i in range(1, 31)] + [f'3 1 7 0 900 {y} 0', 'wait 3000']))
    snap('opened'); line(66, 250); say_('brush'); line(83, 330); say_('smudge'); line(69, 420); say_('eraser')
    for _ in range(3): key(90, 8, 60)
    o.append('wait 3000'); say_('undo')
    for f in (1.6, 1.6, 1.6): o.append('4 0 1 8 640 400 3\nwait 1500')
    say_('zoom-in'); key(48, 8, 4000); say_('zoom-out'); snap('page')
    if photo: o.append(N(r.FILED + 16 * 7 + 6, 8000)); say_('photo'); o.append(N(7, 2000))
    o.append(N(r.FILED, 4000)); say_('save')
    for k, n in enumerate(('png', 'jpg', 'svg', 'pdf', 'ai', 'slop', 'psd')): o.append(N(10 + k, 1500000)); say_('export-' + n)
    o.append(N(4, 6000)); say_('again'); snap('again')
    more = {'T': T, **({'DS_LEFT': os.environ['LEFT']} if os.environ.get('LEFT') else {})}
    ended, lines, seen = watch(program, folder, '\n'.join(o) + '\nwait 500\n', more, float(os.environ.get('LONGEST', 7200)), 1); f = open(folder + '/table.txt', 'w'); was = 0
    def say(s): print(s, flush=True); f.write(s + '\n')
    say(f'{layers} layers, {strokes} strokes, {smudges} smudges, {pools} pools, a page of {page} x {page}, {size:.0f} MB'); say('what              seconds  most app MB  most chip MB  said')
    for i, (t, l) in enumerate(lines):
        m = re.search(r'WORK (\S+): .*?held (\d+) MB, most (\d+)', l)
        if not m: continue
        top = max([q[1] for q in seen if was <= q[0] <= t] or [0]); said = [x.split('robot: ')[1] for s, x in lines if was < s <= t and 'robot: ' in x]; say(f'{m[1]:16s} {t - was:8.1f} {top:12.0f} {m[3]:>13s}  {"; ".join(said)[:200]}'); was = t
    say(f'ended: {ended} after {lines[-1][0] / 60 if lines else 0:.0f} minutes'); bad = ended != 0
    for t, l in lines:
        if 'WRONG' in l or 'blood crash' in l or 'failed' in l: say(f'{t:.0f} s: {l[:220]}'); bad = True
    for n in sorted(os.listdir(K)):
        if n != 'all': say(f'{n}: {os.path.getsize(K + "/" + n) / 1048576:.1f} MB'); os.environ.get('KEEPFILES') and shutil.copy(f'{K}/{n}', folder)
    shutil.rmtree(T, ignore_errors=True); return bad

if __name__ == '__main__':
    what, program, folder = sys.argv[1], os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3]); os.makedirs(folder, exist_ok=True)
    sys.exit(1 if (endure(program, folder, int(sys.argv[4]), int(sys.argv[5]) if len(sys.argv) > 5 else 40000) if what == 'endure' else huge(program, folder, *map(int, sys.argv[4:]))) else 0)
