sudo apt-get install -y -q python3-pil librsvg2-bin poppler-utils > /dev/null 2>&1; cat > /tmp/tt.py <<"PYEND"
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
SHARE = json.loads(os.environ.get('SHARE', '{}')) # where the button lies, for each kind
KINDS = {0: 'png', 1: 'jpg', 2: 'svg', 3: 'pdf', 4: 'ai', 6: 'psd'}
def whole(path, kind):
    """The picture in the file, or what is wrong with it."""
    b = open(path, 'rb').read()
    try:
        if kind in (0, 1, 6): im = Image.open(path); im.load(); return im.convert('RGB')
        if kind == 2:
            import xml.etree.ElementTree as E; E.fromstring(b); q = subprocess.run(['rsvg-convert', '--unlimited', '-w', '1200', '-b', 'white', '-o', '/tmp/x.png', path], capture_output=True)
            return 'can not be read' if q.returncode else Image.open('/tmp/x.png').convert('RGB')
        if b'%%EOF' not in b[-64:]: return 'has no end'
        q = subprocess.run(['pdftoppm', '-png', '-singlefile', '-scale-to', '1200', path, '/tmp/x'], capture_output=True); return 'can not be read' if q.returncode else Image.open('/tmp/x.png').convert('RGB')
    except Exception as e: return f'is broken: {str(e)[:120]}'
def sent(kind, how, slop, first):
    """An export, started by hand, with something in the middle of it. Gives what is wrong, and its picture."""
    sh('am', 'force-stop', A); sh('rm', '-rf', D + '/Shared'); u = sh('stat', '-c', '%u:%g', '/data/data/' + A).strip(); open('/tmp/e.json', 'w').write(json.dumps(dict(kind=kind)))
    for a, b in ((slop, 'autosave.slop'), ('/tmp/e.json', 'export.json')): subprocess.run(['adb', 'push', a, '/data/local/tmp/x'], capture_output=True, timeout=60); sh('cp', '/data/local/tmp/x', f'{D}/{b}')
    sh(f'chown -R {u} {D}; restorecon -R {D}'); subprocess.run(['adb', 'logcat', '-c'], timeout=60); start(); [time.sleep(1) for _ in range(40) if 'the drawing itself painted' not in log()]; time.sleep(3); was = pid(); sh('input', 'tap', '2388', '62'); time.sleep(1.5); sh('input', 'tap', '1930', '500'); time.sleep(1.5); sh('input', 'tap', *map(str, SHARE[str(kind)])); t0 = time.time(); said = lambda: [l for l in log().split('\n') if 'drawslop: export ' in l]
    if how: time.sleep(max(.3, first * random.Random(f'{kind}{how}').uniform(.15, .7)) if first else 1)
    early = bool(said())
    if how in ('home', 'home and ended'): sh('input', 'keyevent', 'KEYCODE_HOME')
    if how == 'home and ended': time.sleep(2); sh('am', 'kill', A)
    if how == 'another app': sh('am', 'start', '-a', 'android.settings.SETTINGS')
    if how == 'screen off': sh('input', 'keyevent', 'KEYCODE_SLEEP')
    if how == 'turned': sh('settings', 'put', 'system', 'user_rotation', '1')
    if how == 'another size': sh('wm', 'size', '1500x1300')
    if how == 'battery saver': sh('dumpsys', 'battery', 'unplug'); sh('settings', 'put', 'global', 'low_power', '1')
    if how == 'short of memory': sh('am', 'send-trim-memory', A, 'RUNNING_CRITICAL')
    if how in ('home', 'another app', 'screen off', 'home and ended'): time.sleep(6); mid = bool(said()); sh('input', 'keyevent', 'KEYCODE_WAKEUP'); sh('wm', 'dismiss-keyguard'); sh('am', 'start', '-n', f'{A}/.Main')
    for _ in range(60):
        if said() or not pid() or how == 'home and ended': break
        time.sleep(2)
    took = time.time() - t0; time.sleep(3); subprocess.run(['adb', 'exec-out', 'screencap', '-p'], stdout=open(f'{O}/x{kind}-{how or "peace"}.png'.replace(' ', '-'), 'wb'), timeout=60)
    sh('settings', 'put', 'system', 'user_rotation', '0'); sh('wm', 'size', 'reset'); sh('settings', 'put', 'global', 'low_power', '0'); sh('dumpsys', 'battery', 'reset'); files = [f for f in sh('ls', D + '/Shared').split('\n') if f.strip()]; l = log(); note = ' (it was done before that)' if how and early else ''
    if any(q in l for q in ('FATAL EXCEPTION', 'Fatal signal')) or how != 'home and ended' and pid() != was: return 'the app ended' + note, None, took
    if not files: return None if how == 'home and ended' else 'no file' + note, None, took
    to = f'{O}/x{kind}-{how or "peace"}.{KINDS[kind]}'.replace(' ', '-'); open(to, 'wb').write(subprocess.run(['adb', 'exec-out', 'cat', f"'{D}/Shared/{files[0]}'"], capture_output=True, timeout=120).stdout); v = whole(to, kind)
    if isinstance(v, str): return f'the file {v}, {os.path.getsize(to)} bytes, {files}' + note, None, took
    return note.strip() or None, v, took
if sys.argv[2] == 'exports': # tablet_try.py FOLDER exports DRAWING : every kind, with each of these things in the middle of it
    wrong = 0
    for kind in map(int, os.environ.get('ONLY', '0,1,2,3,4,6').split(',')):
        said, ref, took = sent(kind, '', sys.argv[3], 0); print(f'{KINDS[kind]}: in peace {said or "right"}, {took:.0f} s', flush=True); wrong += bool(said)
        for how in ('home', 'another app', 'screen off', 'turned', 'another size', 'battery saver', 'short of memory', 'home and ended'):
            v, im, t = sent(kind, how, sys.argv[3], took)
            if im and ref:
                k = sum(ImageChops.difference(ref.filter(ImageFilter.BoxBlur(2)), im.resize(ref.size).filter(ImageFilter.BoxBlur(2))).convert('L').histogram()[25:])
                if k > 200: v = f'{k} dots are not as in the one made in peace'
            print(f'{KINDS[kind]}, {how}: {v or "right"}, {t:.0f} s', flush=True); wrong += bool(v) and not v.startswith('(')
    sys.exit(wrong > 0)
wrong = 0
for s in map(int, sys.argv[2:]):
    t = time.time(); v = session(s); wrong += bool(v); print(f'{s}: ' + ('\n    '.join(v) or 'right') + f', {time.time() - t:.0f} s', flush=True)
sys.exit(wrong > 0)
PYEND
export SHARE='{"0":[1706,1064],"1":[1706,956],"2":[1706,1004],"3":[1706,944],"4":[1706,1284],"6":[1706,1064]}'; cp shot/open.slop /tmp/o.slop; ONLY=6 timeout 1250 python3 /tmp/tt.py $OUT/t exports /tmp/o.slop; for f in $OUT/t/*.png; do cp $f $OUT/; done; true
