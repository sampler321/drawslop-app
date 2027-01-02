"""flash_try.py script FROM TO SIZE [PAGE] : a script for mp.sh, gb.sh or real.sh: every brush from number FROM to TO in black, SIZE large, one long stroke each on a new page, with pictures while the pen is down.
flash_try.py judge FOLDER : looks at them for colours that nobody asked for, and for paint on the bars. A flash is there for one picture only, so what is compared at rest never shows it."""
import sys, os, math, re
ROBOT = 3000000000
def script(a, b, size):
    o = [f'echo "99 0 0 0 0 0 0 {ROBOT + 9}"', 'echo "wait 100"', 'snap base']
    for k in range(a, b):
        o.append(f'echo "99 0 0 0 0 0 0 {ROBOT + 5}"'); o.append('echo "wait 200"'); o.append(f'echo "99 0 0 0 0 0 0 {ROBOT + 26} {k} {size} 0"'); o.append('echo "wait 60"')
        # Too wobbly for a clean shape: while a slow computer makes a picture the pen is held still.
        for i in range(25):
            x, y = 260 + 760 * i / 24, 450 + 190 * math.sin(i / 3.2) + 38 * (i % 2); o.append(f'echo "{1 if i == 0 else 2} 1 7 0 {x:.1f} {y:.1f} {.35 + .6 * abs(math.sin(i / 5)):.2f}"'); o.append('echo "wait 16"')
            if i in (1, 4, 9, 15, 22): o.append(f'snap {k}-{i}')
        o.append(f'echo "3 1 7 0 {x:.1f} {y:.1f} 0"'); o.append(f'snap {k}-up'); o.append('echo "wait 1500"'); o.append(f'snap {k}-rest')
    return '\n'.join(o) + '\n'
def judge(d):
    from PIL import Image, ImageChops
    base = Image.open(f'{d}/base.png').convert('RGB'); w, h = base.size; bad = 0; names = {int(m[1]): m[2].strip() for m in re.finditer(r'brush (\d+) of \d+: (.*)', open(f'{d}/log.txt', errors='replace').read())}
    page = [round(v * w / 1280) for v in (240, 130, 880, 740)]; bars = [[round(v * w / 1280) for v in q] for q in ((0, 0, 360, 48), (1232, 300, 1280, 800))]
    v = {}
    for m in (re.fullmatch(r'(\d+)-(\w+)\.png', n) for n in os.listdir(d)):
        if m: v.setdefault(int(m[1]), []).append(m[2])
    for k in sorted(v):
        seen = []
        for n in sorted(v[k], key=lambda n: {'up': 98, 'rest': 99}.get(n) or int(n)):
            p = Image.open(f'{d}/{k}-{n}.png').convert('RGB'); r, g, b = p.crop(page).split(); hi, lo = ImageChops.lighter(ImageChops.lighter(r, g), b), ImageChops.darker(ImageChops.darker(r, g), b)
            seen.append((n, sum(ImageChops.subtract(hi, lo).histogram()[60:]), sum(lo.histogram()[:200]), sum(ImageChops.difference(p.crop(bars[1]), base.crop(bars[1])).convert('L').histogram()[90:])))
        # Some brushes have colours of their own: those are there at rest too. And paint that was there stays there, but for water, which runs and dries.
        own = seen[-1][1]; most = 0
        for n, c, ink, bar in seen:
            why = (f'{c} coloured dots, {own} at rest' if c > own * 1.3 + 60 else '') + (f' {bar} dots on the bars' if bar > 400 else '') + (f' only {ink} of {most} dots of paint left' if ink < most * .6 - 2000 else ''); most = max(most, ink)
            if why: print(f'{k} {names.get(k, "")} {n}: {why}'); bad += 1
    print(f'{sum(map(len, v.values()))} pictures of {len(v)} brushes, {bad} to look at'); return bad > 0
if __name__ == '__main__':
    if sys.argv[1] == 'script': print(script(int(sys.argv[2]), int(sys.argv[3]), float(sys.argv[4])), end='')
    else: sys.exit(judge(sys.argv[2]))
