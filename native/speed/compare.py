#!/usr/bin/env python3
"""compare.py OLD NEW [ROUNDS] [STEP…] : the same heavy drawing in two versions of the Linux app, by turns on the same computer, without a graphics card. For each thing people do it
counts what the processor spent, chip work included, and takes the best of all rounds: other programs only ever add to it. Ends with 1 when the new version needs clearly more.
The drawing was made by robots. A script goes on by its own clock, so both do exactly the same work."""
import gzip, math, os, resource, shutil, subprocess, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__))
W, H = 1280, 800
MORE = 1.1  # so many times the old one is clearly more; the same version against itself stays within 3%

def tap(x, y): return [f'10 0 1 0 {x} {y} 0', f'1 0 1 0 {x} {y} 0.5', f'3 0 1 0 {x} {y} 0.5', 'wait 400']
def key(k, f=0): return [f'5 0 0 {f} 0 0 0 {k}', f'6 0 0 {f} 0 0 0 {k}']
def wave(y, n=90):
    p = [(W * .25 + W * .5 * i / n, y + H * .06 * math.sin(i / 9)) for i in range(n + 1)]
    return ['1 1 1 0 %.1f %.1f 0.3' % p[0]] + ['2 1 1 0 %.1f %.1f %.3f' % (x, y, .3 + .4 * math.sin(3.14 * i / n)) for i, (x, y) in enumerate(p[1:])] + ['3 1 1 0 %.1f %.1f 0' % p[-1], 'wait 1500']
def fingers(dx, dy, z=1, n=60):
    o = [f'1 2 {q} 0 {W / 2 + (q * 2 - 3) * 120} {H / 2} 0.5' for q in (1, 2)]
    for i in range(1, n + 1): o += [f'2 2 {q} 0 {W / 2 + dx * i // n + (q * 2 - 3) * 120 * (1 + (z - 1) * i / n):.2f} {H / 2 + dy * i // n} 0.5' for q in (1, 2)]
    return o + [f'3 2 {q} 0 {W / 2 + dx + (q * 2 - 3) * 120 * z:.2f} {H / 2 + dy} 0.5' for q in (1, 2)] + ['wait 2500']
def drag(): # everything selected, and moved with the mouse
    o = tap(W / 2 - 69, 26) + key(27) + key(65, 8) + ['wait 600', f'10 0 1 0 {W / 2} {H / 2} 0', f'1 0 1 0 {W / 2} {H / 2} 0.5']
    return o + [f'2 0 1 0 {W / 2 + i * 4} {H / 2 + i * 2} 0.5' for i in range(1, 41)] + [f'3 0 1 0 {W / 2 + 160} {H / 2 + 80} 0', 'wait 2500'] + key(90, 8) + ['wait 2000']
def smudge(n=90): # the last of the live brushes takes paint along
    o = tap(387, 26) + tap(200, 235) + tap(500, 610) + tap(720, 70) + key(27) + ['1 1 1 0 300 400 0.6']
    return o + ['2 1 1 0 %.1f %.1f 0.7' % (300 + 600 * i / n, 400 + 150 * math.sin(i / 6)) for i in range(1, n + 1)] + ['3 1 1 0 900 400 0', 'wait 1500']
def pen(a, b, h, n=40): return [f'1 1 7 0 {a[0]} {a[1]} 0.5'] + [f'2 1 7 0 {a[0] + (b[0] - a[0]) * i / n:.1f} {a[1] + (b[1] - a[1]) * i / n + h * math.sin(i / 6):.1f} 0.6' for i in range(1, n + 1)] + [f'3 1 7 0 {b[0]} {b[1]} 0', 'wait 60']
def erase(): return tap(479, 26) + key(27) + pen((300, 420), (900, 420), 60, 60) + pen((350, 250), (800, 600), 40, 60) + ['wait 2500']
def water(): # lines over watercolour that still runs
    o = tap(387, 26) + tap(200, 235) + tap(500, 175) + key(27) + pen((300, 300), (560, 420), 40) + pen((330, 420), (600, 300), 50) + tap(387, 26) + tap(200, 279) + tap(500, 253) + key(27)
    for i in range(4): o += pen((250 + i * 60, 250 + i * 20), (900, 300 + i * 70), 30)
    return o + ['wait 5000']
STEPS = {
    'open': [],
    'paint': wave(H * .4) + wave(H * .5) + wave(H * .6) + key(90, 8) + ['wait 1500'],
    'move the page': fingers(200, 120) + fingers(-420, -160),
    'zoom': fingers(0, 0, 2.2) + fingers(0, 0, .4),
    'drag all': drag(),
    'smudge': smudge(),
    'erase': erase(),
    'water': water(),
}

CACHE = {} # the shaders the driver has made: kept from one run to the next, as on anybody's computer
def once(program, step, picture=None):
    T = tempfile.mkdtemp()
    try:
        os.mkdir(T + '/d')
        with gzip.open(HERE + '/heavy.slop.gz') as a, open(T + '/d/autosave.slop', 'wb') as b: shutil.copyfileobj(a, b)
        with open(T + '/s', 'w') as f: f.write('\n'.join(['wait 3000'] + STEPS[step] + ([f'snap {picture}'] if picture else [])) + '\n')
        a = resource.getrusage(resource.RUSAGE_CHILDREN)
        env = dict(os.environ, HOME=T, DS_DATA=T + '/d', DS_SIZE=f'{W}x{H}x1', DS_SCRIPT=T + '/s', LIBGL_ALWAYS_SOFTWARE='1', MESA_SHADER_CACHE_DIR=CACHE[program], MESA_SHADER_CACHE_MAX_SIZE='2G')
        r = subprocess.run([program], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=600)
        b = resource.getrusage(resource.RUSAGE_CHILDREN)
        if r.returncode or b'NOT OPEN' in r.stdout: sys.exit(f'{program}, {step}: ended with {r.returncode}\n' + r.stdout.decode(errors='replace')[-2000:])
        return b.ru_utime + b.ru_stime - a.ru_utime - a.ru_stime
    finally: shutil.rmtree(T, ignore_errors=True)

if __name__ == '__main__':
    old, new = map(os.path.abspath, sys.argv[1:3]); rounds = int(sys.argv[3]) if len(sys.argv) > 3 else 4
    store = tempfile.TemporaryDirectory(); CACHE.update({old: store.name + '/old', new: store.name + '/new'})
    if old == new: sys.exit('give it two copies')
    if os.environ.get('PICTURES'):
        for s in STEPS: once(new, s, f"{os.environ['PICTURES']}/{s.replace(' ', '-')}.png")
    bad = 0; steps = ['open'] + [s for s in sys.argv[4:] or STEPS if s != 'open']; t = {s: {old: [], new: []} for s in steps}
    for p in (old, new):
        for s in steps: once(p, s) # not counted: fills that store
    for r in range(rounds): # all steps in every round: a computer that gets slow for a while then spoils a round of each, and not all of one
        for s in steps:
            for p in ((old, new) if r % 2 == 0 else (new, old)): t[s][p].append(once(p, s))
    print(f'{"seconds of processor":22}{"old":>8}{"new":>8}')
    for s in steps:
        a, b = (min(t[s][p]) - (min(t['open'][p]) if s != 'open' else 0) for p in (old, new)) # besides opening it, which is in each of them
        slow = b > a * MORE and b - a > .25; bad |= slow
        print(f'{s:22}{a:8.2f}{b:8.2f}  {(b / a - 1) * 100:+.0f}%{"  CLEARLY SLOWER" if slow else ""}   all: {" ".join("%.2f" % x for x in t[s][old])} | {" ".join("%.2f" % x for x in t[s][new])}')
    sys.exit(bad)
