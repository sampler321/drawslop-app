sudo apt-get install -y -q python3-pil > /dev/null 2>&1; cat > /tmp/tt.py <<"PYEND"
#!/usr/bin/env python3
"""tablet_try.py FOLDER SEED... : what a tablet does to an app, at random, in the real app on a tablet that is on (adb) and has it. Somebody draws, smudges and rubs out with a pen, and in the middle of it the tablet
is turned, the window gets another size or other dots, the app is left and comes back, another app is in front, the screen goes off, memory gets short, or Android ends the app once it is away. Every line has to be
in the drawing, no crash, and opened again the page has to be the same. PNGs, the log and what was done go to FOLDER."""
import json, os, random, re, subprocess, sys, threading, time
from PIL import Image, ImageChops, ImageFilter
O = sys.argv[1]; os.makedirs(O, exist_ok=True); D = '/data/data/app.drawslop/files/Drawslop'; A = 'app.drawslop'
def sh(*a, t=60):
    try: return subprocess.run(['adb', 'shell', *a], capture_output=True, text=True, timeout=t).stdout.replace('\r', '')
    except subprocess.TimeoutExpired: return ''
pid = lambda: sh('pidof', A).strip()
def start():
    n = log().count('first picture'); sh('am', 'start', '-n', f'{A}/.Main')
    for _ in range(40):
        if log().count('first picture') > n or n and pid(): break
        time.sleep(1)
    time.sleep(4)
def log(): return subprocess.run(['adb', 'logcat', '-d'], capture_output=True, text=True, errors='replace', timeout=60).stdout
def drawing():
    """What was saved: how many strokes, and of which kinds."""
    for _ in range(3):
        b = subprocess.run(['adb', 'exec-out', 'cat', D + '/autosave.slop'], capture_output=True, timeout=60).stdout
        try: d = json.loads(b); return b, sum(len(l['items']) + sum(len(g['items']) for g in l.get('groups', []) if 'items' in g) for l in d['doc']['layers'])
        except ValueError: time.sleep(1)
    return b, -1
def shot(name):
    for _ in range(2): sh('input', 'keycombination', '113', '7'); time.sleep(1.5) # the whole page
    time.sleep(3); b = subprocess.run(['adb', 'exec-out', 'screencap', '-p'], capture_output=True, timeout=60).stdout; open(f'{O}/{name}.png', 'wb').write(b); return Image.open(f'{O}/{name}.png').convert('RGB')
def session(seed):
    R = random.Random(seed); did, bad = [], []; say = did.append; size = [2560, 1800]; turned = 0
    sh('am', 'force-stop', A); sh('rm', '-rf', D + '/autosave.slop', D + '/Drawings'); sh('settings', 'put', 'system', 'accelerometer_rotation', '0'); sh('settings', 'put', 'system', 'user_rotation', '0'); sh('wm', 'size', 'reset'); sh('wm', 'density', 'reset')
    subprocess.run(['adb', 'logcat', '-c'], timeout=60); start(); first = pid(); lines, last = 0, None
    if not first: return ['it does not run']
    def happens():
        """One of them. True: the app was left, and the pen with it."""
        nonlocal turned
        c = R.random()
        if c < .25: turned = R.randrange(4); say(f'turned {turned}'); sh('settings', 'put', 'system', 'user_rotation', str(turned))
        elif c < .45: w, h = R.choice([(1500, 1300), (1280, 1800), (2560, 1200), (1800, 1800), (2000, 1400)]); say(f'size {w}x{h}'); sh('wm', 'size', f'{w}x{h}'); size[:] = w, h
        elif c < .5: q = R.choice([240, 320, 400]); say(f'density {q}'); sh('wm', 'density', str(q))
        elif c < .62: q = R.choice(['RUNNING_MODERATE', 'RUNNING_LOW', 'RUNNING_CRITICAL']); say(q); sh('am', 'send-trim-memory', A, q)
        elif c < .76: say('home'); sh('input', 'keyevent', 'KEYCODE_HOME'); return True
        elif c < .88: say('another app'); sh('am', 'start', '-a', 'android.settings.SETTINGS'); return True
        else: say('screen off'); sh('input', 'keyevent', 'KEYCODE_SLEEP'); return True
        return False
    def back():
        time.sleep(R.choice([.3, 1, 3]))
        if R.random() < .3: q = R.choice(['BACKGROUND', 'COMPLETE', 'MODERATE']); say(q); sh('am', 'send-trim-memory', A, q)
        if R.random() < .3: time.sleep(2); say('Android ends it'); sh('am', 'kill', A); time.sleep(1)
        sh('input', 'keyevent', 'KEYCODE_WAKEUP'); sh('wm', 'dismiss-keyguard'); start()
        if not pid(): bad.append('it did not come back')
    for step in range(int(os.environ.get('STEPS', 12))):
        tool = R.choice('BBBSSE') if lines else 'B'; sh('input', 'keyevent', {'B': '30', 'S': '47', 'E': '33'}[tool]); time.sleep(.3)
        v = re.findall(r'(\d+)x(\d+)', sh('wm', 'size')); w, h = map(int, v[-1]) if v else (2560, 1800); w, h = (h, w) if turned % 2 else (w, h)
        at = lambda: (R.randint(int(w * .25), int(w * .75)), R.randint(int(h * .25), int(h * .75))); a, b = at(), at(); cut = R.random() < .6; ms = 3200 if cut else R.choice([500, 1200])
        if tool == 'S' and last: a = tuple((p + q) // 2 for p, q in zip(*last)) # there is paint
        say(f'{tool} {a} {b} {ms}')
        t = threading.Thread(target=sh, args=('input', 'stylus', 'swipe', *map(str, (*a, *b, ms)))); t.start(); gone = False
        if cut: time.sleep(1.4 + R.random() * 1.4); gone = happens() # it takes up to a second before the pen comes down
        t.join()
        if tool == 'B': lines += 1; last = a, b
        if cut: last = None
        if gone: back()
        elif R.random() < .15 and happens(): back()
        time.sleep(R.choice([.2, 1, 2]))
        if not pid(): bad.append(f'it ended in step {step}'); break
    sh('wm', 'size', 'reset'); sh('wm', 'density', 'reset'); sh('settings', 'put', 'system', 'user_rotation', '0'); time.sleep(6); sh('input', 'keyevent', '30')
    if pid():
        x = shot(f'{seed}-screen'); sh('input', 'keyevent', 'KEYCODE_HOME'); time.sleep(5); b, n = drawing(); open(f'{O}/{seed}.slop', 'wb').write(b); sh('am', 'force-stop', A); start(); time.sleep(8); y = shot(f'{seed}-again'); W, H = x.size
        say(f'{lines} lines drawn, {n} strokes in the drawing, smudges among them'); box = (int(W * .12), int(H * .14), int(W * .88), int(H * .92))
        if n < 0: bad.append('the drawing can not be read')
        elif n < lines and not any(q.startswith('E ') for q in did): bad.append(f'{lines - n} of {lines} lines are gone')
        d = ImageChops.difference(x.crop(box), y.crop(box)).convert('L').filter(ImageFilter.BoxBlur(1)); k = sum(d.histogram()[25:])
        if k > 300: bad.append(f'opened again {k} dots are not the same, at {d.point(lambda v: 255 if v > 24 else 0).getbbox()}')
    l = log(); open(f'{O}/{seed}-log.txt', 'w').write('\n'.join(q for q in l.split('\n') if 'drawslop' in q or 'F DEBUG' in q or 'FATAL' in q)); open(f'{O}/{seed}-did.txt', 'w').write('\n'.join(did))
    for q in l.split('\n'):
        if ' drawslop' in q and ('crash' in q or 'graphics were lost' in q) or 'FATAL EXCEPTION' in q or 'Fatal signal' in q: bad.append(q[30:200]); break
    return bad
wrong = 0
for s in map(int, sys.argv[2:]):
    t = time.time(); v = session(s); wrong += bool(v); print(f'{s}: ' + ('\n    '.join(v) or 'right') + f', {time.time() - t:.0f} s', flush=True)
sys.exit(wrong > 0)
PYEND
STEPS=9 timeout 570 python3 /tmp/tt.py $OUT/t 24201 24202 24203 24204; cp $OUT/t/* $OUT/ 2>/dev/null; true
