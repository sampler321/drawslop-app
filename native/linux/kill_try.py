#!/usr/bin/env python3
"""kill_try.py PROGRAM SEED… : what is left of a drawing when the app is killed at a moment nobody chose, as by an empty battery. Lines are drawn one after the other, in real time; then it
is opened again. It has to start, with a drawing that is whole and lacks no more than what was drawn in the last few seconds. HEAVY=FILE.slop.gz: with that drawing to begin with."""
import gzip, json, os, random, re, shutil, signal, subprocess, sys, tempfile, time
BEHIND = float(os.environ.get('BEHIND', 6.5)) # seconds of work that may be gone

def shapes(d):
    f = d + '/autosave.slop'
    try: return len(json.load(open(f))['shapes'])
    except FileNotFoundError: return 0

def one(program, seed):
    R = random.Random(seed); T = tempfile.mkdtemp(); d = T + '/d'; os.mkdir(d); had = 0
    try:
        if os.environ.get('HEAVY'):
            with gzip.open(os.environ['HEAVY']) as a, open(d + '/autosave.slop', 'wb') as b: shutil.copyfileobj(a, b)
            had = shapes(d)
        o = ['wait 2500']
        for i in range(120): # more than fit in the longest wait, or it is over before it is killed
            y = 100 + i * 5; o += [f'1 1 7 0 300 {y} 0.5'] + [f'2 1 7 0 {300 + k * 40} {y + k % 3} 0.6\nwait 12' for k in range(1, 16)] + [f'3 1 7 0 900 {y} 0', f'stat line{i}', f'wait {R.choice([50, 200, 500, 900])}']
        open(T + '/s', 'w').write('\n'.join(o) + '\n')
        env = dict(os.environ, HOME=T, DS_DATA=d, DS_SIZE='1280x800x1', DS_SCRIPT=T + '/s', DS_REAL='1', LIBGL_ALWAYS_SOFTWARE='1', MESA_SHADER_CACHE_DIR='/tmp/random-shaders')
        p = subprocess.Popen(['stdbuf', '-oL', program], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, bufsize=1); t = []; end = None; rest = R.uniform(1, 14)
        os.set_blocking(p.stdout.fileno(), False); a = time.time()
        while time.time() - a < 90:
            l = p.stdout.readline()
            if l and re.search(r'BENCH line\d+ app', l):
                t.append(time.time())
                if end is None: end = time.time() + rest
            if end and time.time() > end or p.poll() is not None: break
            if not l: time.sleep(.004)
        if p.poll() is not None: print(f'{seed}: ended by itself with {p.returncode} after {len(t)} lines, before it was killed  WRONG', flush=True); return True
        os.kill(p.pid, signal.SIGKILL); p.wait(); now = time.time(); left = sorted(os.listdir(d))
        try: before = shapes(d)
        except Exception as e: before = f'not whole: {e}'[:80]
        open(T + '/s2', 'w').write('wait 5000\n5 0 0 0 0 0 0 66\n6 0 0 0 0 0 0 66\nwait 500\n')
        q = subprocess.run([program], env=dict(env, DS_SCRIPT=T + '/s2'), stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=120)
        try: after = shapes(d)
        except Exception as e: after = -1; before = f'{e}'[:80]
        due = had + sum(x < now - BEHIND for x in t); wrong = q.returncode != 0 or after < due
        print(f'{seed}: killed after {now - a:.1f} s, {len(t)} lines drawn, {after - had} there again, {due - had} had to be; in the file {before if isinstance(before, str) else before - had}{"  WRONG " + str(q.returncode) + " " + " ".join(left)[:200] if wrong else ""}', flush=True)
        return wrong
    finally: shutil.rmtree(T, ignore_errors=True)

if __name__ == '__main__': sys.exit(any([one(os.path.abspath(sys.argv[1]), int(s)) for s in sys.argv[2:]]))
