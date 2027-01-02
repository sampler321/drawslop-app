#!/usr/bin/env python3
"""random_try.py PROGRAM FOLDER SEED… : a robot works at random with the tools, colours, layers and panels; then the drawing is opened again. The app may not end by itself, and what was on
the screen has to be what is there when it is opened again: paint that was not brought up to date, or that was saved in another way, shows up like this. On Linux without a window; on a Mac in one. The same
seed does the same again. STEPS: how many things it does in each, 30. SMUDGES=1: smudges for the most part; DEEP=1: after every step the page is compared with the same painted from nothing. KIND=wet, erase, rub, pick, change, tablet, files or layers: mostly live watercolour and oil, erasers of every kind with every brush (rub: on a page that stays full), what is selected and then moved, resized or recoloured (change: by its grips, on blended layers, zoomed meanwhile), what a tablet does in the middle of a stroke (another size, turned, the pen taken away, save now), saving, opening, bringing in and sending out, or clipping, masks, folders and one layer alone. BRUSHES=FILE.abr brings those in first and
paints with them for the most part. What differs is kept in FOLDER, with the drawing and the script."""
import concurrent.futures as cf, json, math, os, random, shutil, subprocess, sys, tempfile, time
from PIL import Image, ImageChops, ImageFilter
SVG = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 200 200"><defs><linearGradient id="g"><stop offset="0" stop-color="#e33"/><stop offset="1" stop-color="#33e"/></linearGradient></defs><path d="M20 20h90v60h-90z" fill="url(#g)"/><circle cx="130" cy="120" r="45" fill="#2a7" fill-opacity=".6"/><path d="M10 190C60 90 120 250 190 110" fill="none" stroke="#111" stroke-width="7"/></svg>'

def script(seed, steps):
    R = random.Random(seed); o = ['wait 1500']; p = o.append
    def tap(x, y, w=None): p(f'10 0 1 0 {x:.0f} {y:.0f} 0\n1 0 1 0 {x:.0f} {y:.0f} 0.5\n3 0 1 0 {x:.0f} {y:.0f} 0.5\nwait {w or R.choice([30, 150, 400])}')
    def key(k, f=0): p(f'5 0 0 {f} 0 0 0 {k}\n6 0 0 {f} 0 0 0 {k}\nwait {R.choice([5, 40, 200])}')
    def let_go(): key(27); key(27)
    def at(): return R.uniform(170, 1110), R.uniform(100, 740)
    W0, H0, K0 = (SIZE + 'x1').split('x')[:3]; TAB = os.environ.get('KIND') == 'tablet'
    def meanwhile(dev, first, often=.05): # what a tablet does in the middle of it. True: the pen is gone
        if not TAB or R.random() > often: return False
        c = R.random(); w, h = int(W0), int(H0)
        if c < .62: # another size, or turned
            for _ in range(R.choice([1, 1, 2, 4])): x, y = R.choice([(h, w), (w, h), (w // 2, h), (w, h * 2 // 3), (w - 64, h - 48), (w + 200, h + 100)]); p(f'size {x} {y} {K0}'); R.random() < .6 and p(f'wait {R.choice([8, 30, 200])}')
        elif c < .8: p('12 0 0 0 0 0 0') # save now: another app is in front
        elif c < .88: p('wait 1200')
        else: p(f'11 {dev} {first} 0 640 400 0\nwait {R.choice([0, 60, 400])}'); return True
        return False
    def upright(): TAB and p(f'size {W0} {H0} {K0}\nwait 60')
    def drag(a, b, n, pen=True, bend=0):
        dev, f, first = (1, 7, 7) if pen else (0, 0, 1)
        p(f'10 0 1 0 {a[0]:.0f} {a[1]:.0f} 0\n1 {dev} {first} 0 {a[0]:.1f} {a[1]:.1f} .4')
        for i in range(1, n + 1):
            p(f'2 {dev} {f} 0 {a[0] + (b[0] - a[0]) * i / n:.1f} {a[1] + (b[1] - a[1]) * i / n + bend * math.sin(i / 6):.1f} {.3 + .5 * abs(math.sin(i / 9)):.2f}')
            if meanwhile(dev, first): return
        if R.random() < .06: p('wait 900') # held still: it snaps to a clean shape
        if os.environ.get('ALL') and R.random() < .1: k, f = R.choice([(90, 8), (90, 24), (78, 24), (69, 0), (66, 0), (86, 0), (87, 0), (65, 0), (46, 0), (27, 0), (68, 8), (71, 8), (77, 0), (13, 0)]); p(f'5 0 0 {f} 0 0 0 {k}\n6 0 0 {f} 0 0 0 {k}') # a key before it is let go of
        p(f'3 {dev} {first} 0 {b[0]:.1f} {b[1]:.1f} 0\nwait {R.choice([0, 8, 60, 400])}')
    def brush():
        if os.environ.get('BRUSHES') and R.random() < .8:
            tap(387, 26, 300); tap(200, 309, 400)
            for _ in range(R.choice([0, 0, 1, 2, 5, 9])): p(f'4 0 1 0 500 500 -{R.randint(1, 3)}\nwait 60')
            p('wait 300'); tap(500, R.choice([175, 253, 331, 409, 487, 565, 640]), 400); return let_go()
        tap(387, 26, 300); tap(200, R.choice([235, 235, 279, 279, 323, 367, 411, 455, 499, 543, 587, 631, 675]), 300); tap(500, R.choice([175, 253, 331, 409, 487]), 300); let_go()
    def colour():
        tap(900, 26, 400); tap(726 + 44 * R.randrange(8), 610 + 44 * R.randrange(3), 200)
        if R.random() < .2: tap(R.uniform(760, 1040), 425, 200) # see-through
        let_go()
    def paint():
        if R.random() < .6: colour()
        if R.random() < .7: brush()
        for _ in range(1 if os.environ.get('LIGHT') else R.randint(1, 4)): drag(at(), at(), R.randint(4, 24 if os.environ.get('LIGHT') else 60), bend=R.uniform(0, 90))
    def select():
        key(86)
        if R.random() < .4: key(65, 8)
        else: drag((150, 90), at(), 6, pen=False)
        for _ in range(R.randint(1, 3)): drag(at(), at(), R.randint(2, 12), pen=False)
        if R.random() < .7: key(*R.choice([(68, 8), (71, 8), (71, 24), (46, 0), (88, 8), (67, 8), (86, 8)]))
        let_go(); key(66)
    def layers():
        tap(1253, 82, 500)
        for _ in range(R.randint(1, 3)):
            c = R.random()
            if c < .35: tap(R.choice([958, 1002, 1046, 1090, 1134]), R.choice([418, 474, 530]), 400)
            elif c < .5: tap(R.uniform(960, 1180), 212, 300)
            elif c < .75: tap(R.choice([1000, 1135]), R.choice([249, 331, 371, 305, 387, 427]), 400)
            else: tap(R.uniform(940, 1190), R.uniform(130, 420), 400)
        let_go()
    def erase():
        key(69)
        for _ in range(R.randint(1, 3)): drag(at(), at(), R.randint(3, 30), bend=R.uniform(0, 60))
        if R.random() < .7: key(66)
    def travel(): # the page moved, zoomed and turned with two fingers
        x, y, r, t = R.uniform(450, 850), R.uniform(300, 500), R.uniform(80, 180), R.uniform(0, 6.28); X, Y, Z, T = x + R.uniform(-250, 250), y + R.uniform(-160, 160), r * R.uniform(.5, 2.2), t + R.choice([0, 0, R.uniform(-1.5, 1.5)]); n = R.randint(4, 30)
        for i in range(n + 2):
            k = min(i, n) / n; c = (x + (X - x) * k, y + (Y - y) * k); q = r + (Z - r) * k; w = t + (T - t) * k
            for f in (1, 2): p(f'{1 if i == 0 else 3 if i > n else 2} 2 {f} 0 {c[0] + q * math.cos(w + f * math.pi):.1f} {c[1] + q * math.sin(w + f * math.pi):.1f} {0 if i > n else .5}')
        p(f'wait {R.choice([0, 60, 400, 1200])}')
        if R.random() < .4: key(48, 8)
    def undo():
        for _ in range(R.randint(1, 5)): key(90, R.choice([8, 8, 24]))
    def look():
        for _ in range(3): p(f'4 0 1 {R.choice([0, 8])} {R.uniform(300, 900):.0f} {R.uniform(200, 600):.0f} {R.choice([-1, 1])}\nwait 30')
        if R.random() < .5: key(48, 8)
    def fill(): colour(); key(71); tap(*at()); key(66)
    def shape(): colour(); key(85); drag(at(), at(), R.randint(3, 12), pen=False); key(66)
    def place():
        if os.environ.get('NOPLACE'): return # on a tablet the system's own window for files opens over the app
        p('99 0 0 0 0 0 0 5\nwait 500\n99 0 0 0 0 0 0 604\nwait 900'); drag(at(), at(), 5, pen=False); key(13); let_go(); key(66)
    def dress(): # what the bars under a selection do: gradients, textures, masks, putting shapes together, turning them over, their order
        if R.random() < .6: shape()
        key(86)
        if R.random() < .5: key(65, 8)
        else: tap(*at(), 300)
        for _ in range(R.randint(1, 3)):
            c = R.random()
            if c < .3:
                tap(672, 695, 600); tap(R.choice([382, 491, 601]), 602, 300); tap(364 + 72 * R.randrange(8), 754, 300)
                if R.random() < .4: tap(740, 707, 300)
                if R.random() < .5: drag(at(), at(), 5, pen=False)
                key(27); key(86); key(65, 8)
            elif c < .6: tap(1140, 695, 600); tap(R.choice([830, 936, 1042, 1148]), R.choice([372, 455, 538, 620, 702]), 500); tap(1190, 89, 300); let_go(); key(86); key(65, 8)
            elif c < .7: tap(560, 695, 300); tap(*at(), 400)
            else: tap(224 + 42 * R.randrange(16), 756, 500)
        let_go(); key(66)
    def groups(): # groups in groups, one shape masked by another, taken apart and put in another order
        for _ in range(R.randint(1, 2)): shape()
        for _ in range(R.randint(1, 3)):
            key(86); drag((150, 90), at(), 6, pen=False); key(71, 8)
            c = R.random()
            if c < .4: tap(560, 695, 300); tap(*at(), 400)
            elif c < .6: key(71, 24)
            elif c < .8: tap(R.choice([686, 728]), 756, 400)
            else: drag(at(), at(), R.randint(2, 8), pen=False)
            let_go()
        key(66)
        if R.random() < .5: tap(30, R.choice([118, 146]), 200)
        paint()
    def mirror(): # what the third button on the right offers: mirror images and grids
        tap(1253, 174, 500)
        for _ in range(R.randint(1, 3)): tap(R.uniform(960, 1200), R.choice([R.uniform(130, 218), R.uniform(262, 420)]), 400) # not the grid: whether it shows is not kept
        let_go(); paint()
    def guides(): # a grid, isometric or perspective; strokes along it, or only the lines to see; a vanishing point dragged
        tap(1253, 174, 500); tap(1060, 256, 500); k = R.randrange(5); tap(*[(980, 132), (1070, 132), (1160, 132), (1000, 182), (1130, 182)][k], 400)
        if k and R.random() < .7: tap(1170, 270, 300)
        if k > 2 and R.random() < .5: drag((486 / .75, 374 if k == 3 else 372), at(), 5, pen=False)
        let_go(); paint()
    def inside(): tap(30, R.choice([90, 118, 146]))
    def blending(): # another way for the brush, or the fills, to mix with what is under them
        if R.random() < .3: key(R.choice([71, 85, 66]))
        tap(30, 653, 400); tap(R.choice([130, 262]), R.uniform(290, 730), 300); let_go(); key(66); paint()
        if R.random() < .5: tap(30, 653, 400); tap(R.choice([130, 262]), R.uniform(290, 730), 300); let_go()
    def size(): tap(30, R.uniform(190, 370)); 
    def pen(): key(80); [tap(*at()) for _ in range(R.randint(2, 6))]; key(13); let_go(); key(66)
    does = [(paint, 32), (erase, 10), (select, 10), (layers, 10), (undo, 10), (look, 4), (travel, 6), (fill, 3), (shape, 4), (dress, 14), (groups, 10), (mirror, 4), (guides, 5), (place, 2), (inside, 3), (blending, 7), (size, 3), (pen, 3), (lambda: (tap(1253, 232, 400), let_go()), 7)]
    def words(): # text: typed, in another font or size, moved, and changed after that
        colour(); key(85); tap(755, 26, 500); tap(810, 92, 2500)
        say = lambda s: [p(f'13 0 0 0 0 0 0 {ord(c)}\nwait {R.choice([0, 8, 40])}') for c in s]
        say(R.choice(['Hello', 'Wave & fox', 'ab\rcd ef', 'Rag 8%'])); p('wait 400')
        if R.random() < .4: tap(1000, 262, 400); tap(1000, R.choice([320, 360, 400]), 700)
        if R.random() < .4: tap(R.uniform(940, 1180), 330, 400)
        let_go(); key(86); key(65, 8)
        if R.random() < .7: drag(at(), at(), R.randint(3, 9), pen=False)
        if R.random() < .5: key(85); tap(755, 26, 500); tap(810, 92, 600); say('x!'); p('wait 300')
        let_go(); key(66)
    if os.environ.get('WORDS'): does.append((words, 25))
    def any_button(): # whatever there is on the screen just now: pressed, held, or dragged like a slider. See src/robot.blood
        for _ in range(R.randint(1, 8)):
            p(f'99 0 0 0 0 0 0 {ROBOT + (RARE if R.random() < .75 else 1000) + R.randrange(100000)}'); dev = R.choice([0, 1, 2]); c = R.random(); dx, dy = (0, 0) if c < .8 else (R.uniform(-60, 60), 0) if c < .9 else (R.uniform(-9, 9), R.uniform(-150, 150))
            if dev < 2: p(f'10 {dev} 7 0 {AIM} 0 0')
            p(f'1 {dev} 7 0 {AIM} 0 .5' + ('\nwait 700' if R.random() < .04 else ''))
            for i in range(1, 7 if dx or dy else 1): p(f'2 {dev} 7 0 {AIM + dx * i / 6:.1f} {dy * i / 6:.1f} .5')
            p(f'3 {dev} 7 0 {AIM + dx:.1f} {dy:.1f} 0\nwait {R.choice([30, 150, 400])}')
    def selected(): # most of what the bars at the bottom can do is only there with something selected
        key(86)
        if R.random() < .6: key(65, 8)
        else: drag((150, 90), at(), 6, pen=False)
        any_button()
        if R.random() < .5: any_button()
        if R.random() < .5: drag(at(), at(), R.randint(2, 9), pen=False)
    press = lambda n, w=300: p(f'99 0 0 0 0 0 0 {n}\nwait {w}') # a button by its number, when it is there
    def alive(): # repeats, outlines and steps between shapes that go on following their first, and their settings
        for _ in range(R.randint(1, 2)): shape()
        key(86); key(65, 8); press(620000, 200); press(R.choice([623050, 623051, 623052]), 400)
        for _ in range(R.randint(2, 6)):
            if R.random() < .5: press(R.choice([623020, 623021, 623022, 623035, 623036, 623039, 623033, 623040]), 200)
            else: any_button()
        if R.random() < .5: drag(at(), at(), R.randint(2, 9), pen=False)
    def sentence(): # words, and then along a line; on a layer of their own, as just those two have to be picked
        press(ROBOT + 7); press(43); key(66); drag(at(), at(), R.randint(8, 30), bend=R.uniform(0, 60)); press(17, 200); press(17, 300); press(4890, 300); press(4888, 1500)
        for c in R.choice(['Hello', 'Wave & fox', 'ab\rcd ef']): p(f'13 0 0 0 0 0 0 {ord(c)}\nwait 8')
        p('wait 300'); any_button(); let_go(); key(86); key(65, 8); press(620000, 200); press(624000, 500); tap(*at(), 300); any_button(); press(620000, 200); press(R.choice([624001, 624002]), 200)
    def photo(): press(ROBOT + 8, 1500 if SLOW else 3000); press(48, 300); press(7110, 1500); any_button(); any_button(); press(R.choice([7111, 7112, 7113])); let_go() # the drawing itself as the picture to draw after
    def corners(): key(65); tap(*at(), 200); drag(at(), at(), 4, pen=False); any_button(); press(R.choice([931, 932, 933, 971, 972, 960]), 200) # the points of a line
    def scene(): # a part of the app one hardly ever sees, and what is in it
        if R.random() < .4: key(86); key(65, 8)
        press(ROBOT + SCENE + R.randrange(16000), 400); any_button(); any_button()
    def backup(): # made, and brought back, by its own buttons; a question for a folder is answered by the robot
        press(ROBOT + SCENE + 31, 800); press(604004, 2500); press(604006, 2500); press(604005, 2500); press(604011, 300); press(604014, 3000); press(ROBOT + 22); press(ROBOT + 7)
    def any_key(): key(R.choice([27, 46, 13, 9, 32, 37, 38, 39, 40, 8]) if R.random() < .3 else R.randint(65, 90), R.choice([0, 0, 8, 8, 24, 16]))
    def shut(): p(f'99 0 0 0 0 0 0 {ROBOT + 7}\nwait 100') # all panels away
    if os.environ.get('ALL'): does = [(any_button, 35), (selected, 30), (alive, 8), (sentence, 5), (photo, 2), (corners, 6), (scene, 22), (backup, 2), (any_key, 6), (paint, 30), (fill, 3), (erase, 4), (select, 4), (travel, 3), (undo, 3), (shape, 4), (shut, 14), (lambda: drag(at(), at(), R.randint(3, 12), pen=False), 4)]
    def smudge(): # with the brush it had, or with another one of any kind; several that lie over each other, or apart
        if R.random() < .5: brush()
        key(83); b = at(); near = R.random() < .5
        for _ in range(R.randint(1, 5)):
            a = (b[0] + R.uniform(-90, 90), b[1] + R.uniform(-90, 90)) if near else at(); b = at(); drag(a, b, R.randint(4, 40), bend=R.uniform(0, 90))
        if R.random() < .6: key(66)
    def cut(): # what is there, cut in pieces, some of it taken away or moved
        key(69)
        for _ in range(R.randint(1, 4)): drag(at(), at(), R.randint(3, 30), bend=R.uniform(0, 60))
        if R.random() < .5: key(90, 8)
        key(66)
    press_ = lambda n, w=100: p(f'99 0 0 0 0 0 0 {ROBOT + n}\nwait {w}'); hand = lambda k: press_(HAND + 8 * R.randrange(400000) + k); stack = lambda ks: press_(LAYER + 24 * R.randrange(40000) + R.choice(ks), R.choice([20, 200, 600]))
    def strokes(most=4): b = at(); [drag(b if R.random() < .5 else at(), b := at(), R.randint(4, 40), bend=R.uniform(0, 90)) for _ in range(R.randint(1, most))]
    def any_paint(): R.random() < .6 and colour(); hand(0); strokes(3)
    def wet(): R.random() < .7 and colour(); R.random() < .8 and hand(1); strokes()
    def rub(): hand(2); strokes(); R.random() < .3 and undo(); key(66)
    def pick(): # everything, a part, or one thing; then moved, pulled at a corner or the turning dot, coloured, copied or put in another order
        key(86)
        if R.random() < .3: key(65, 8)
        elif R.random() < .6: drag((R.uniform(170, 600), R.uniform(90, 350)), at(), 6, pen=False)
        else: tap(*at(), 200)
        for _ in range(R.randint(1, 4)):
            c = R.random()
            if c < .45: drag(at(), at(), R.randint(2, 14), pen=False)
            elif c < .6: tap(900, 26, 400); tap(726 + 44 * R.randrange(8), 610 + 44 * R.randrange(3), 200); key(27); key(86)
            elif c < .7: undo()
            elif c < .85: any_button()
            else: key(*R.choice([(68, 8), (71, 8), (71, 24), (46, 0), (67, 8), (86, 8), (37, 0), (39, 16)]))
        let_go(); key(66)
    def grip(): # by a corner, a side or the turning dot, with the wheel or two fingers in between; wider in one place; then another colour, another blend mode of its layer, undone
        g = lambda k: press_(GRIP + 8 * R.randrange(40000) + k, 60); g(R.choice([6, 7, 7, 7]))
        for _ in range(R.randint(1, 4)):
            c = R.random()
            if c < .68:
                g(R.choice([0, 1, 2, 3, 3, 4, 4, 5, 5])); dev, f = R.choice([(0, 0), (1, 7)]); x, y, n, m = R.uniform(-320, 320), R.uniform(-240, 240), R.randint(3, 22), R.choice([0, 0, 0, 16, 32, 8]); z = R.randint(1, n) if R.random() < .35 else 0
                p(f'10 {dev} 1 0 {AIM} 0 0\n1 {dev} {f} {m} {AIM} 0 .5')
                for i in range(1, n + 1):
                    p(f'2 {dev} {f} {m} {AIM + x * i / n:.1f} {y * i / n + 20 * math.sin(i / 3):.1f} .5')
                    if i == z: p(f'4 0 1 {R.choice([0, 8])} {R.uniform(300, 900):.0f} {R.uniform(200, 600):.0f} {R.choice([-2, -1, 1, 2])}\nwait {R.choice([0, 30, 200])}')
                    if R.random() < .1: p(f'wait {R.choice([16, 120, 500])}')
                    if meanwhile(dev, f): break
                p(f'3 {dev} {f} {m} {AIM + x:.1f} {y:.1f} 0\nwait {R.choice([0, 8, 60, 400])}')
            elif c < .78: tap(900, 26, 400); tap(726 + 44 * R.randrange(8), 610 + 44 * R.randrange(3), 200); key(27)
            elif c < .84: x = R.choice([309, 430]); drag((30, x), (30, x + R.choice([-90, -40, 40, 90])), R.randint(3, 12), pen=False)
            elif c < .9: stack([9, 10, 13, 11])
            elif c < .95: undo()
            else: key(*R.choice([(68, 8), (71, 8), (71, 24), (37, 0), (39, 16), (67, 8), (86, 8), (88, 8)]))
        if R.random() < .6: let_go(); key(66)
    def pile(): [stack([0, 1, 5, 7, 7, 8, 9, 11, 11, 11, 12, 13, 14, 14, 15, 16, 23]) if R.random() < .6 else hand(R.choice([3, 3, 4, 5, 5, 6, 7, 7])) for _ in range(R.randint(1, 4))]
    def near(): [stack([17, 18, 19, 19, 20, 21, 21, 22]) for _ in range(R.randint(1, 3))] # closer, turned, undone and done again
    def out(): # an export, and the same things happen to it
        press_(10 + R.randrange(7), 20)
        for _ in range(R.randint(1, 5)): meanwhile(1, 7, .9); p(f'wait {R.choice([0, 30, 300])}')
        p('wait 20000')
    def filed(): # saved, opened, brought in and sent out, in any order
        for _ in range(R.randint(1, 4)): press_(FILED + 16 * (7 * R.randrange(1000) + R.choice([0, 1, 2, 5, 6, 0, 1, 2, 5, 6, 3, 4] if os.environ.get('SLOWER') else [0, 1, 2, 5, 6])) + R.choice([0, 1, 1, 13, 13, 3, 4, 5, 6, 7, 8, 9, 9, 9, 9, 10, 11, 11, 12]), R.choice([20, 300, 2500]))
        if R.random() < .3: key(13) # what was placed stays there
        let_go(); key(66)
    K = os.environ.get('KIND'); more = [(any_paint, 12), (near, 12), (undo, 6), (travel, 5)]
    if K == 'wet': does = [(wet, 45), (rub, 7), (smudge, 7), (pick, 5), (pile, 7), (fill, 2)] + more
    if K == 'erase': does = [(rub, 45), (wet, 7), (smudge, 4), (pile, 6), (fill, 4), (shape, 5), (pick, 3)] + more
    if K == 'rub': does = [(lambda: (hand(2), strokes(2), R.random() < .3 and undo(), key(66)), 38), (any_paint, 38), (wet, 7), (smudge, 4), (near, 6), (undo, 3), (travel, 4)] # a page that stays full, or there is nothing left to compare
    if K == 'change': does = [(grip, 50), (lambda: (stack([0, 1]), stack([9]), any_paint()), 18), (wet, 4), (rub, 2), (smudge, 4), (shape, 6), (pile, 4), (near, 3), (undo, 2), (travel, 4), (fill, 2)] # many strokes of every kind on blended layers, changed by their grips
    if K == 'tablet': does = [(any_paint, 22), (smudge, 16), (wet, 12), (grip, 16), (rub, 10), (shape, 5), (pile, 5), (out, 5), (near, 4), (undo, 3), (travel, 4), (fill, 2)]; does = [((lambda g: lambda: (upright(), g(), upright()))(g), n) for g, n in does]
    if K == 'files': does = [(filed, 34), (backup, 3), (any_paint, 22), (wet, 6), (smudge, 6), (shape, 7), (pile, 7), (pick, 5), (rub, 4), (near, 4), (undo, 2)]
    if K == 'pick': does = [(pick, 45), (shape, 7), (wet, 5), (rub, 5), (groups, 5), (smudge, 4), (pile, 4)] + more
    if K == 'layers': does = [(pile, 45), (groups, 8), (inside, 6), (shape, 6), (wet, 7), (rub, 7), (pick, 7), (smudge, 5)] + more
    if os.environ.get('SMUDGES'): does = [(smudge, 45), (paint, 18), (cut, 9), (select, 9), (travel, 8), (undo, 8), (layers, 6), (fill, 3), (shape, 3)]
    if os.environ.get('BRUSHES'):
        does = [d for d in does if d[0] is not place]; tap(387, 26, 500); tap(617, 93, 500); tap(398, 228, 9000); let_go()
    if K == 'files' and not os.environ.get('GIFTS'): import robot_gifts; o += [f'99 0 0 0 0 0 0 {ROBOT + 9}', 'wait 100'] + robot_gifts.lines(random.Random(1), ROBOT)
    paint(); paint(); [any_paint() for _ in range(6 if K == 'rub' else 0)]; [(stack([0]), stack([9]), any_paint(), R.random() < .4 and shape()) for _ in range(4 if K == 'change' else 0)]
    for i in range(steps):
        p(f'stat {i}'); R.choices([d[0] for d in does], [d[1] for d in does])[0]()
        if os.environ.get('DEEP'): press_(23, 9000); p(f'snap @{i}-a.png\nsize {int(W0) - 64} {int(H0) - 48} {K0}\nwait 300\nsize {W0} {H0} {K0}\nwait 50'); press_(24, 6000); p(f'snap @{i}-b.png'); press_(25, 20) # as it is, and painted from nothing
    if os.environ.get('ALL'): # whatever was hidden, locked or only inside something: paint to look at, on a layer of its own
        shut(); press(43); tap(30, 90, 200)
        for _ in range(3 if os.environ.get('LIGHT') else 2): shut(); paint()
    if SLOW: return '\n'.join(l for l in o if not l.startswith('stat')) + '\n'
    return '\n'.join(o) + '\n'

# What src/robot.blood does for a script: event 99 with one of these numbers. A place at AIM is the middle of the button it chose.
ROBOT, AIM, RARE = 3000000000, -20000, 500000; GRIP, FILED = 60000000, 70000000
HOST = os.environ.get('HOST', sys.platform); SLOW = HOST in ('android', 'darwin', 'win', 'win32') # short waits: on Windows everything is painted without a graphics card; (the app with a window on a Mac as well); there the clock of a script is the real one, and the tablet GitHub's computer plays ends by itself in full drawings
SCENE, LAYER, HAND, KEEP = 700000, 800000, 50000000, 100000000
def checks(O):
    """After a while of pressing everything (ALL=1): at rest, on the screen as painted from nothing, all undone and done again, every export, opened again. Wrong things are in the log as "robot: WRONG"."""
    c = lambda n, w=300: f'99 0 0 0 0 0 0 {ROBOT + n}\nwait {min(w, 3500) if SLOW else w}\n'; W, H, K = (SIZE + 'x1').split('x')[:3]; number = int(O.split('/')[-1]) if O.split('/')[-1].isdigit() else 0
    anew = 'anew 500\n' if HOST == 'mac' else '' if HOST == 'darwin' else f'size {int(W) - 64} {int(H) - 48} {K}\nwait 1500\nsize {W} {H} {K}\nwait 500\n' + c(1)
    exports = ''.join(c(k, 20) for k in range(10, 17)) + f'wait {20000 if HOST == "darwin" else 150000}\n' if HOST != 'android' and number % int(os.environ.get('EXPORTS', 4)) == 0 else ''
    return c(1, 15000) + c(6) + c(KEEP + number, 100) + f'snap {O}-screen.png\n' + anew + f'wait {3000 if SLOW else 5000}\nsnap {O}-anew.png\n' + c(2, 3000) + f'snap {O}-begin.png\n' + c(3, 300) + c(1, 6000) + f'snap {O}-redone.png\n' + exports + c(4, 300) + c(1, 15000) + f'snap {O}-again.png\n' + c(6)

def show(picture): # the whole page, with nothing over it
    key = lambda k, f=0: f'5 0 0 {f} 0 0 0 {k}\n6 0 0 {f} 0 0 0 {k}\nwait 300\n'; tap = lambda x, y: f'10 0 1 0 {x} {y} 0\n1 0 1 0 {x} {y} .5\n3 0 1 0 {x} {y} .5\nwait 500\n'
    shut = key(66) + key(75, 8) * 2 # the list of keys, open and shut: any other panel goes with it
    studio = tap(387, 26) + tap(661, 93) + tap(1253, 128) + shut # Brush Studio stays through that: its button in the list of brushes always opens it, the one on the right shuts it
    mirror = tap(1253, 174) + tap(968, 148) + shut # the line of a mirror is not kept with the drawing
    rest = f'99 0 0 0 0 0 0 {ROBOT + 7}\nwait 300\n' # all layers back, when one was shown alone: that is not kept either
    return key(27) * 3 + rest + shut + studio + mirror + key(66) + key(48, 8) + f'10 0 1 0 1275 795 0\nwait 7000\nsnap {picture}\nwait 1500\n'

def smudges():
    """A coloured line, a smudge over it, a second smudge over the first but clear of the line. Then the line goes, and its colour with it, out of both: the second once kept it."""
    tap = lambda x, y, w=500: f'10 0 1 0 {x} {y} 0\n1 0 1 0 {x} {y} .5\n3 0 1 0 {x} {y} .5\nwait {w}\n'
    key = lambda k, f=0: f'5 0 0 {f} 0 0 0 {k}\n6 0 0 {f} 0 0 0 {k}\nwait 400\n'
    pen = lambda a, b: f'1 1 7 0 {a[0]} {a[1]} .7\n' + ''.join(f'2 1 7 0 {a[0] + (b[0] - a[0]) * i / 60:.1f} {a[1] + (b[1] - a[1]) * i / 60:.1f} .8\n' for i in range(1, 61)) + f'3 1 7 0 {b[0]} {b[1]} 0\nwait 1500\n'
    colour = lambda i, j: tap(900, 26) + tap(726 + 44 * i, 610 + 44 * j) + key(27)
    return 'wait 3000\n' + colour(0, 1) + tap(387, 26) + tap(200, 235) + tap(500, 175) + key(27) + ''.join(pen((x, 230), (x, 430)) for x in (284, 290, 296)) \
        + colour(4, 1) + tap(387, 26) + tap(200, 235) + tap(500, 610) + tap(720, 70) + key(27) + pen((230, 320), (700, 320)) + pen((352, 220), (352, 600)) \
        + key(86) + ''.join(tap(x, 410) + key(46) for x in (290, 284, 296))

# With UNDO=1: one more line, on a layer of its own (the one in use may be locked) and Inside off, so there is nothing left to redo; then all of it undone and done again has to give the same picture.
LAST = '5 0 0 0 0 0 0 66\n6 0 0 0 0 0 0 66\nwait 300\n10 0 1 0 1253 232 0\n1 0 1 0 1253 232 .5\n3 0 1 0 1253 232 .5\nwait 500\n10 0 1 0 30 90 0\n1 0 1 0 30 90 .5\n3 0 1 0 30 90 .5\nwait 400\n1 1 7 0 300 300 .4\n2 1 7 0 340 330 .5\n2 1 7 0 380 340 .5\n3 1 7 0 400 350 0\nwait 1500\n'
ROUND = '5 0 0 8 0 0 0 90\n6 0 0 8 0 0 0 90\nwait 40\n' * 260 + 'wait 2000\n' + '5 0 0 24 0 0 0 90\n6 0 0 24 0 0 0 90\nwait 40\n' * 260 + 'wait 3000\n'

SCALE = float(os.environ.get('SCALE', 1)) # dots to a point of the interface: 1.5 is a laptop at 150 percent
SIZE = '1280x800' if sys.platform == 'darwin' else f'{round(1280 * SCALE)}x{round(800 * SCALE)}x{SCALE:g}'
def fit(script): # every place in a script, for a screen that is so much finer
    if SCALE == 1: return script
    o = []
    for l in script.split('\n'):
        w = l.split()
        if len(w) >= 7 and w[0].isdigit() and float(w[4]) > -10000: w[4], w[5] = f'{float(w[4]) * SCALE:.1f}', f'{float(w[5]) * SCALE:.1f}'; l = ' '.join(w)
        o.append(l)
    return '\n'.join(o)

def one(program, folder, seed, steps, play=None, few=600):
    T = tempfile.mkdtemp(); os.mkdir(T + '/d'); t = time.time(); O = f'{folder}/{seed}'
    try:
        with open(T + '/place.svg', 'w') as f: f.write(SVG)
        for n, s in ((('screen', script(seed, steps) + LAST + show(f'{O}-screen.png') + ROUND + show(f'{O}-again.png')),) if os.environ.get('UNDO') and not play else (('screen', (play or script(seed, steps)) + show(f'{O}-screen.png')), ('again', 'wait 3000\n' + show(f'{O}-again.png')))):
            with open(f'{O}-{n}.txt', 'w') as f: f.write(fit(s).replace('snap @', f'snap {O}-'))
            env = dict(os.environ, HOME=T, DS_DATA=T + '/d', DS_SIZE=SIZE, DS_SCRIPT=f'{O}-{n}.txt', DS_DIALOG=os.environ.get('BRUSHES') or T + '/place.svg', LIBGL_ALWAYS_SOFTWARE='1', MESA_SHADER_CACHE_DIR='/tmp/random-shaders')
            with open(f'{O}-{n}.log', 'w') as log:
                try: r = subprocess.run([program], env=env, stdout=log, stderr=subprocess.STDOUT, timeout=float(os.environ.get('LONGEST', 600))).returncode
                except subprocess.TimeoutExpired: return seed, 'too long', time.time() - t
            if os.path.exists(T + '/d/autosave.slop'): shutil.copy(T + '/d/autosave.slop', O + '.slop')
            if r: return seed, f'ended with {r} ({n})', time.time() - t
        for n in ('screen', 'again'): # the graphics of a rented Mac can hang for good, in whatever runs then: that says nothing about the app
            if not os.path.exists(f'{O}-{n}.png'): return seed, 'graphics hung' if 'GPU Hang' in open(f'{O}-screen.log').read() + (open(f'{O}-again.log').read() if os.path.exists(f'{O}-again.log') else '') else f'no picture ({n})', time.time() - t
        if os.environ.get('DEEP') and not all(os.path.exists(f'{O}-{i}-b.png') for i in range(steps)): return seed, 'no pictures in between', time.time() - t
        for i in range(steps if os.environ.get('DEEP') else 0):
            w = unlike(f'{O}-{i}-a.png', f'{O}-{i}-b.png')
            if w and sum(ImageChops.difference(*(Image.open(f'{O}-{i}-{k}.png').convert('RGB').filter(ImageFilter.BoxBlur(3)) for k in 'ab')).convert('L').histogram()[21:]) >= 60: return seed, f'differs after step {i} from the same painted from nothing: {w}', time.time() - t
        a, b = (Image.open(f'{O}-{n}.png').convert('RGB').crop([round(v * SCALE) for v in (160, 112, 1140, 744)]) for n in ('screen', 'again')) # clear of what floats at the edges, and of a message at the top
        # Where edges cross, or the same shape lies on itself, a rim may be a trace harder when one was painted after the other: that is how edges are laid, and nothing one can see.
        d = ImageChops.difference(a, b).convert('L'); h = d.histogram(); much, some = sum(h[41:]), sum(h[9:])
        # Many of those, along a whole line, are still nothing one can see: no more than a dot wide. Spread over the dots around it such a rim gets weaker; an area that differs does not.
        e = d.filter(ImageFilter.BoxBlur(1)).histogram(); rims = few > 100 and some <= 5000 and sum(e[9:]) < some * .9 and sum(e[25:]) <= max(40, some * .08)
        return seed, None if much <= 12 and some <= few or rims else f'differs in {some} dots, {much} of them clearly, at {d.point(lambda v: 255 if v > 8 else 0).getbbox()}', time.time() - t
    finally: shutil.rmtree(T, ignore_errors=True)

def fills(program, folder):
    """Textured, faint and see-through fills, each with a full one on it: that has to be full. What the first left in the stencil once turned the second inside out."""
    import gzip
    T = tempfile.mkdtemp(); os.mkdir(T + '/d'); P = f'{folder}/fills.png'
    with gzip.open(os.path.dirname(os.path.abspath(__file__)) + '/fills.slop.gz') as a, open(T + '/d/autosave.slop', 'wb') as b: shutil.copyfileobj(a, b)
    with open(T + '/s', 'w') as f: f.write('wait 5000\n' + show(P))
    env = dict(os.environ, HOME=T, DS_DATA=T + '/d', DS_SIZE='1280x800' if sys.platform == 'darwin' else '1280x800x1', DS_SCRIPT=T + '/s', LIBGL_ALWAYS_SOFTWARE='1', MESA_SHADER_CACHE_DIR='/tmp/random-shaders')
    subprocess.run([program], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=200); shutil.rmtree(T, ignore_errors=True)
    p = Image.open(P).convert('RGB'); full = lambda q: q[0] > 200 and q[1] < 110 and q[2] < 60; bad = 0
    for i in range(6):
        x, y = 173 + i % 3 * 336.5, 117.5 + i // 3 * 328 # the corner of each, on a screen of 1280 x 800
        inside = [p.getpixel((round(x + a), round(y + b))) for a in range(115, 146, 5) for b in range(100, 171, 5)]; outside = [p.getpixel((round(x + a), round(y + b))) for a in (58, 70, 200, 215) for b in range(35, 80, 5)]
        if not all(map(full, inside)) or any(map(full, outside)): bad += 1
    print(f'fills on fills: {bad} of 6 wrong' if bad else 'fills on fills: right', flush=True); return bad

def holes(program, folder):
    """A solid shape on a gradient that turns. That is a net of triangles, and where they meet a sample was missed: the next shape had a hole there."""
    import gzip
    T = tempfile.mkdtemp(); os.mkdir(T + '/d'); P = f'{folder}/holes.png'
    with gzip.open(os.path.dirname(os.path.abspath(__file__)) + '/holes.slop.gz') as a, open(T + '/d/autosave.slop', 'wb') as b: shutil.copyfileobj(a, b)
    with open(T + '/s', 'w') as f: f.write(f'wait 4000\n5 0 0 0 0 0 0 9\n6 0 0 0 0 0 0 9\nwait 3000\nsnap {P}\nwait 1500\n')
    env = dict(os.environ, HOME=T, DS_DATA=T + '/d', DS_SIZE='1280x800' if sys.platform == 'darwin' else '1600x1000x1.25', DS_SCRIPT=T + '/s', LIBGL_ALWAYS_SOFTWARE='1', MESA_SHADER_CACHE_DIR='/tmp/random-shaders')
    subprocess.run([program], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=200); shutil.rmtree(T, ignore_errors=True)
    p = Image.open(P).convert('RGB'); x = p.load(); off = lambda q: sum(abs(u - v) for u, v in zip(q, (74, 79, 90)))
    on = [(i, j) for j in range(0, p.size[1], 3) for i in range(0, p.size[0], 3) if off(x[i, j]) < 14]; l, t, r, b = min(q[0] for q in on) + 6, min(q[1] for q in on) + 6, max(q[0] for q in on) - 6, max(q[1] for q in on) - 6
    bad = sum(off(x[i, j]) > 24 for j in range(t, b) for i in range(l, r)); whole = (r - l) * (b - t)
    print(f'a shape on a gradient that turns: {f"{bad} holes" if bad else "whole"} in {whole} dots', flush=True); return bad > 0 or whole < 50000

def held(program, folder):
    """What is picked is moved, and gets another colour, on a chip as slow as a tablet's (DS_SLOW): while it is still picked the page has to show what it shows once nothing is. All the live watercolour on
    top of a layer was gone as long as one stroke of it was picked; and a layer with running water in it stayed coarse after it got another colour."""
    import json
    at = lambda x, y: dict(x=x, y=y); corner = lambda x, y: dict(p=at(x, y), i=at(x, y), o=at(x, y), smooth=False, w=.8); ink = lambda c: dict(r=c[0], g=c[1], b=c[2], a=1.0)
    line = lambda a, b, c, **k: dict(paths=[dict(a=[corner(*a), corner(*b)])], fill=False, stroke=True, sc=ink(c), brush=dict(min_size=1.0, **k))
    dabs = [line((120 + i % 32 * 66, 120 + i // 40 * 110), (190 + i % 32 * 66, 200 + i // 40 * 110), (.1, .1, .15), size=16.0, mode=4, dab=dict(main=dict(tip=3, spacing=.09))) for i in range(320)]
    wets = [line((500 + i * 200, 500), (400 + i * 200, 1150), ((1, .9, 0), (0, .3, 1))[i % 2], size=120.0, mode=5, at=120.0) for i in range(8)]
    key = lambda k, f=0, w=300: f'5 0 0 {f} 0 0 0 {k}\n6 0 0 {f} 0 0 0 {k}\nwait {w}\n'; tap = lambda x, y, w: f'10 0 0 0 {x} {y} 0\n1 0 0 0 {x} {y} .5\n3 0 0 0 {x} {y} .5\nwait {w}\n'
    def pull(a, b, n=10): return f'10 0 0 0 {a[0]} {a[1]} 0\n1 0 0 0 {a[0]} {a[1]} .5\n' + ''.join(f'2 0 0 0 {a[0] + (b[0] - a[0]) * i / n:.1f} {a[1] + (b[1] - a[1]) * i / n:.1f} .5\nwait 25\n' for i in range(1, n + 1)) + f'3 0 0 0 {b[0]} {b[1]} .5\n'
    out = []
    def play(name, v, go, shots):
        T = tempfile.mkdtemp(); os.mkdir(T + '/d'); P = lambda n: f'{folder}/held-{name}-{n}.png'
        with open(T + '/d/autosave.slop', 'w') as f: json.dump(dict(v=1, doc=dict(layers=[dict(name='One', items=list(range(len(v))))], w=2400.0, h=1600.0, paper=0.0), shapes=v, areas=[]), f)
        with open(T + '/s', 'w') as f: f.write('wait 3000\n' + go(lambda n: f'snap {P(n)}\nwait 400\n'))
        env = dict(os.environ, HOME=T, DS_DATA=T + '/d', DS_SIZE='1280x800' if sys.platform == 'darwin' else '1280x800x1', DS_SCRIPT=T + '/s', DS_SLOW='2', LIBGL_ALWAYS_SOFTWARE='1', MESA_SHADER_CACHE_DIR='/tmp/random-shaders')
        try: subprocess.run([program], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=float(os.environ.get('LONGEST', 600)))
        except subprocess.TimeoutExpired: out.append(f'{name}: it never came to rest') if sys.platform != 'darwin' else print(f'{name}: too long', flush=True); return # with the water gone it was painted without end. The graphics of a rented Mac can hang
        finally: shutil.rmtree(T, ignore_errors=True)
        if not all(os.path.exists(P(n)) for n in shots + ['free']): out.append(f'{name}: no picture'); return
        end = Image.open(P('free')).convert('RGB').crop((140, 90, 685, 640))
        for n in shots: # the lines around what is picked come on top: only paint that is missing counts, and paint that is not as full as it should be
            a = Image.open(P(n)).convert('RGB').crop((140, 90, 685, 640)); pale = sum(ImageChops.subtract(a, end).convert('L').histogram()[40:])
            if pale > 600: out.append(f'{name}, {n}: {pale} dots lack paint')
    none = key(27) * 3 + 'wait 3000\n'
    wheel = lambda a: (950 + 122 * math.cos(a), 322 + 122 * math.sin(a))
    turn = f'10 0 0 0 {wheel(2)[0]:.0f} {wheel(2)[1]:.0f} 0\n1 0 0 0 {wheel(2)[0]:.0f} {wheel(2)[1]:.0f} .5\n' + ''.join(f'2 0 0 0 {wheel(2 + i * .06)[0]:.0f} {wheel(2 + i * .06)[1]:.0f} .5\nwait 30\n' for i in range(20))
    # One stroke of the water: picked and moved; moved and made larger.
    with cf.ThreadPoolExecutor(int(os.environ.get('JOBS', 2))) as x: go = [x.submit(play, *p) for p in (
     ('moved', dabs + wets, lambda snap: key(86) + tap(584, 439, 600) + pull((584, 439), (592, 470)) + 'wait 2500\n' + snap('down') + none + snap('free'), ['down']),
     ('larger', dabs + wets, lambda snap: key(86) + tap(584, 439, 600) + pull((584, 439), (584, 449)) + 'wait 1500\n' + pull((626, 610), (650, 640)) + 'wait 2500\n' + snap('down') + none + snap('free'), ['down']),
     # Picked and moved in one go, straight from the brush, with the water on top painted a moment before: a picture while it is in the hand.
     ('at-once', dabs + wets, lambda snap: key(86) + tap(584, 439, 600) + pull((584, 439), (592, 470)) + 'wait 3000\n' + key(27) * 2 + key(66, 0, 1500) + key(86, 0, 30) + pull((253, 150), (253, 156)).rsplit('3 0 0 0', 1)[0] + snap('hand')
         + '3 0 0 0 253 156 .5\nwait 2500\n' + snap('down') + none + snap('free'), ['hand', 'down']),
     # All of it in another colour: a touch, and then the wheel turned and held.
     ('coloured', dabs + wets, lambda snap: key(86) + key(65, 8) + tap(900, 26, 800) + tap(932, 264, 100) + turn + 'wait 1200\n' + snap('held') + f'3 0 0 0 {wheel(3.14)[0]:.0f} {wheel(3.14)[1]:.0f} .5\nwait 700\n' + snap('let-go') + none + snap('free'), ['held', 'let-go']))]
    for g in go: g.result()
    print('\n'.join(out + [f'what is in the hand: {len(out)} wrong' if out else 'what is in the hand: right']), flush=True); return bool(out)

def grained(program, folder):
    """A drawing that is opened with a printed grain on its layer: three red lines, that have to be there and to have that grain. The Mac showed an empty page until something was drawn."""
    import json
    corner = lambda x, y: dict(p=dict(x=x, y=y), i=dict(x=x, y=y), o=dict(x=x, y=y), smooth=False, w=.8); bad = []
    line = lambda y: dict(paths=[dict(a=[corner(200, y), corner(2000, y + 100)])], fill=False, stroke=True, sc=dict(r=.8, g=.2, b=.2, a=1.0), brush=dict(size=90.0, min_size=1.0))
    for grain in (0, 1, 2, 5, 9):
        T = tempfile.mkdtemp(); os.mkdir(T + '/d'); P = f'{folder}/grain-{grain}.png'
        with open(T + '/d/autosave.slop', 'w') as f: json.dump(dict(v=1, doc=dict(layers=[dict(name='One', items=[0, 1, 2], grain=grain, grain_ink=.42)], w=2400.0, h=1600.0, paper=0.0), shapes=[line(300), line(700), line(1100)], areas=[]), f)
        with open(T + '/s', 'w') as f: f.write(f'wait 7000\nsnap {P}\nwait 1500\n')
        env = dict(os.environ, HOME=T, DS_DATA=T + '/d', DS_SIZE='1280x800' if sys.platform == 'darwin' else '1280x800x1', DS_SCRIPT=T + '/s', LIBGL_ALWAYS_SOFTWARE='1', MESA_SHADER_CACHE_DIR='/tmp/random-shaders')
        subprocess.run([program], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=200); shutil.rmtree(T, ignore_errors=True)
        full = paint = 0
        for q in Image.open(P).convert('RGB').crop((150, 120, 1000, 720)).getdata(): paint += q[0] - q[1] > 12; full += q[0] - q[1] > 130
        if paint < 8000 or grain and full > .97 * paint: bad.append(f'grain {grain}: {paint} dots of paint, {full} of them full')
    print('\n'.join(bad) if bad else 'grain on a layer: right', flush=True); return bool(bad)

def holed_drawing():
    """Broad strokes inside a page that has thirty small holes, as one that was rubbed out here and there: the drawing, and the holes."""
    R = random.Random(5); at = lambda x, y: dict(x=x, y=y); corner = lambda x, y: dict(p=at(x, y), i=at(x, y), o=at(x, y), smooth=False, w=1.0)
    holes = [(R.uniform(100, 2300), R.uniform(100, 1500)) for _ in range(30)]; ring = [[at(0, 0), at(2400, 0), at(2400, 1600), at(0, 1600)]] + [[at(x - 12, y - 12), at(x - 12, y + 12), at(x + 12, y + 12), at(x + 12, y - 12)] for x, y in holes]
    b = dict(size=150.0, min_size=1.0, mode=4, dab=dict(main=dict(spacing=.08, flow=1.0, contrast=0.0), ps=dict(a=dict(hard=1.0)), p_grain=0.0))
    v = [dict(paths=[dict(a=[corner(120, y), corner(2280, y)])], fill=False, stroke=True, sc=dict(r=.8, g=.2, b=.2, a=1.0), brush=b, area=ring) for y in range(150, 1500, 200)]
    return dict(v=1, doc=dict(layers=[dict(name='One', items=list(range(len(v))))], w=2400.0, h=1600.0, paper=0.0), shapes=v, areas=[]), holes
def holed(program, folder, shown=None):
    """The same on the screen: paint is missing in the holes and nowhere else. iPad and Mac left out some of the rest."""
    import json
    d, holes = holed_drawing(); P = shown or f'{folder}/holed.png'
    if not shown:
        T = tempfile.mkdtemp(); os.mkdir(T + '/d')
        with open(T + '/d/autosave.slop', 'w') as f: json.dump(d, f)
        with open(T + '/s', 'w') as f: f.write('wait 5000\n' + show(P))
        env = dict(os.environ, HOME=T, DS_DATA=T + '/d', DS_SIZE='1280x800' if sys.platform == 'darwin' else '1280x800x1', DS_SCRIPT=T + '/s', LIBGL_ALWAYS_SOFTWARE='1', MESA_SHADER_CACHE_DIR='/tmp/random-shaders')
        subprocess.run([program], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=200); shutil.rmtree(T, ignore_errors=True)
    im = Image.open(P).convert('RGB'); x = im.load(); red = lambda q: q[0] - q[1] > 90; on = [(i, j) for j in range(im.size[1]) for i in range(im.size[0]) if red(x[i, j])]
    if not on: print('a page with holes: no paint at all', flush=True); return True
    # The first stroke begins at 120 - 75 and the last one ends at 1350 + 75: that is where the page lies.
    l, t = min(q[0] for q in on), min(q[1] for q in on); k = (max(q[1] for q in on) + 1 - t) / 1350; bad = 0; n = 0
    for y in range(150, 1500, 200):
        for dy in (-50, 0, 50):
            for u in range(120, 2280, 8):
                if min(max(abs(u - a), abs(y + dy - b)) for a, b in holes) < 24: continue
                n += 1; bad += not red(x[int(l + (u - 45) * k), int(t + (y + dy - 75) * k)])
    print(f'a page with holes: {bad} of {n} places have lost their paint' if bad else 'a page with holes: right', flush=True); return bad > 0

def running():
    """Broad watercolour that still runs when the next stroke is made, with several brushes: a script, with a picture of each as it is on the screen and as it is painted from nothing."""
    press = lambda n, w=100: [f'99 0 0 0 0 0 0 {ROBOT + n}', f'wait {w}']; o = press(9)
    def pen(a, b, n=24): return [f'10 0 1 0 {a[0]} {a[1]} 0', f'1 1 7 0 {a[0]} {a[1]} .6'] + [f'2 1 7 0 {a[0] + (b[0] - a[0]) * i / n:.1f} {a[1] + (b[1] - a[1]) * i / n + 30 * math.sin(i / 5):.1f} .7' for i in range(1, n + 1)] + [f'3 1 7 0 {b[0]} {b[1]} 0']
    for v in range(2, 6):
        o += press(5, 300) + press(7, 300) + press(HAND + 8 * (v * 37 + 5) + 1, 200) + pen((550, 150), (1000, 280)) + ['wait 120'] + pen((250, 250), (750, 650)) + ['wait 90'] + pen((650, 325), (850, 450)) + [f'wait {40 + v * 30}']
        o += press(HAND + 8 * (v * 11 + 3), 20) + pen((450, 600), (950, 350), 10) + ['wait 15'] + pen((350, 400), (850, 625), 10) + ['wait 15'] + press(1, 7000) + [f'snap {v}-a', 'anew 500', 'wait 300'] + press(1, 5000) + [f'snap {v}-b']
    return o
def ran(program, folder):
    """On a chip that is told to be slow, where such strokes are painted in strips: what was begun before the water moved on lay there twice. iPad and Mac only."""
    T = tempfile.mkdtemp(); os.mkdir(T + '/d'); F = folder + '/ran-'
    with open(T + '/s', 'w') as f: f.write('wait 3000\n' + '\n'.join(f'snap {F}{l[5:]}.png' if l.startswith('snap ') else l for l in running()) + '\nwait 500\n')
    env = dict(os.environ, HOME=T, DS_DATA=T + '/d', DS_SIZE='1280x800', DS_SCRIPT=T + '/s', DS_SPEED='75000'); subprocess.run([program], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=300); shutil.rmtree(T, ignore_errors=True)
    bad = [f'brush {v}: {w}' for v in range(2, 6) if (w := unlike(f'{F}{v}-a.png', f'{F}{v}-b.png'))]
    print('\n'.join(bad) if bad else 'water that runs under new strokes: right', flush=True); return bool(bad)

def hiding():
    """A few strokes, and over them two layers, the upper one clipped to the lower; that lower one is hidden, and seen all the same while the upper one is shown alone, from close by; then all are back, and the whole page with them, in one go. Nothing may be left of it."""
    press = lambda n, w=100: [f'99 0 0 0 0 0 0 {ROBOT + n}', f'wait {w}']; o = press(9); lay = lambda k, more, w=100: press(LAYER + 24 * more + k, w)
    def pen(a, b, n=12): return [f'10 0 1 0 {a[0]} {a[1]} 0', f'1 1 7 0 {a[0]} {a[1]} .6'] + [f'2 1 7 0 {a[0] + (b[0] - a[0]) * i / n:.1f} {a[1] + (b[1] - a[1]) * i / n:.1f} .7' for i in range(1, n + 1)] + [f'3 1 7 0 {b[0]} {b[1]} 0', 'wait 60']
    for v in range(4):
        o += press(5, 300) + press(7, 300) + press(HAND + 8 * (v * 23 + 2), 200) + pen((200, 120), (420, 200)) + pen((900, 650), (1080, 690)) + lay(0, 0) + press(HAND + 8 * (v * 23 + 2), 200)
        for i in range(9): o += pen((250 + i * 80, 130), (330 + i * 70, 690))
        o += lay(0, 1) + press(HAND + 8 * (v * 31 + 4), 100)
        for i in range(9): o += pen((220, 130 + i * 60), (1060, 160 + i * 60))
        o += lay(11, 2, 1500) + press(7, 300) + lay(5, 1, 300) + press(HAND + 16 + 5, 300) + lay(19, 3, 4000) + press(1, 5000) + [f'snap {v}-a', 'anew 500', 'wait 300'] + press(1, 4000) + [f'snap {v}-b']
    return o
def hidden(program, folder):
    T = tempfile.mkdtemp(); os.mkdir(T + '/d'); F = folder + '/hidden-'
    with open(T + '/s', 'w') as f: f.write('wait 3000\n' + '\n'.join(f'snap {F}{l[5:]}.png' if l.startswith('snap ') else l for l in hiding()) + '\nwait 500\n')
    env = dict(os.environ, HOME=T, DS_DATA=T + '/d', DS_SIZE='1280x800', DS_SCRIPT=T + '/s', DS_SPEED='15000'); subprocess.run([program], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=300); shutil.rmtree(T, ignore_errors=True)
    bad = [f'brush {v}: {w}' for v in range(4) if (w := unlike(f'{F}{v}-a.png', f'{F}{v}-b.png'))]
    print('\n'.join(bad) if bad else 'a layer hidden on the way: right', flush=True); return bool(bad)

MODES = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 16, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29]
def mixed(b, s, m):
    """What colour s on colour b gives in blend mode m (src/blends.blood), worked out by itself: the same formulas as blendf() in native/shaders.hlsl.h."""
    lum = lambda c: .3 * c[0] + .59 * c[1] + .11 * c[2]; one = lambda v: min(1, max(0, v)); sat = lambda c: max(c) - min(c)
    def setl(c, l):
        c = [v + l - lum(c) for v in c]; n, x = min(c), max(c)
        if n < 0: c = [l + (v - l) * l / (l - n) for v in c]
        if x > 1: c = [l + (v - l) * (1 - l) / (x - l) for v in c]
        return c
    def sets(c, t): n, x = min(c), max(c); return [(v - n) * (t / (x - n) if x > n else 0) for v in c]
    whole = {10: lambda: setl(s, lum(b)), 11: lambda: setl(b, lum(s)), 16: lambda: b, 18: lambda: s if lum(s) < lum(b) else b, 19: lambda: s if lum(s) > lum(b) else b, 27: lambda: setl(sets(s, sat(b)), lum(b)), 28: lambda: setl(sets(b, sat(s)), lum(b))}
    if m in whole: return whole[m]()
    return [{0: lambda: s, 1: lambda: b * s, 2: lambda: b + s - b * s, 3: lambda: 2 * b * s if b < .5 else 1 - 2 * (1 - b) * (1 - s), 4: lambda: min(b, s), 5: lambda: max(b, s), 6: lambda: one(b / (1 - s)), 7: lambda: 1 - one((1 - b) / s),
             8: lambda: 2 * b * s + b * b * (1 - 2 * s) if s < .5 else math.sqrt(b) * (2 * s - 1) + 2 * b * (1 - s), 9: lambda: abs(b - s), 12: lambda: 2 * b * s if s < .5 else 1 - 2 * (1 - b) * (1 - s), 13: lambda: one(b + s - 1), 14: lambda: one(b + s),
             20: lambda: 1 - one((1 - b) / (2 * s)) if s < .5 else one(b / (2 - 2 * s)), 21: lambda: one(b + 2 * s - 1), 22: lambda: min(b, 2 * s) if s < .5 else max(b, 2 * s - 1), 23: lambda: float(b + s >= .999), 24: lambda: b + s - 2 * b * s, 25: lambda: one(b - s),
             26: lambda: one(b / s), 29: lambda: b + (2 * s - 1) * (b * (1 - b) if s < .5 else ((((16 * b - 12) * b + 4) * b if b < .25 else math.sqrt(b)) - b))}[m]() for b, s in zip(b, s)]
def mixes(program, folder, shown=None):
    """Every blend mode on every kind of paint, two pairs of colours: a line, one inside its layer, a fill, dabs, stamps, and a line in an area. In the middle it has to be the colour that the formula gives, and beside it nothing may have changed."""
    import json
    S, B = ((.85, .35, .2), (.2, .7, .9)), ((.3, .6, .7), (.8, .25, .4)); at = lambda x, y: dict(x=x, y=y); corner = lambda x, y: dict(p=at(x, y), i=at(x, y), o=at(x, y), smooth=False, w=1.0); ink = lambda c: dict(r=c[0], g=c[1], b=c[2], a=1.0); v = []
    box = lambda x, y, w, h, c, **k: dict(paths=[dict(a=[corner(x, y), corner(x + w, y), corner(x + w, y + h), corner(x, y + h)], closed=True)], fill=True, stroke=False, fc=ink(c), **k)
    for p in (0, 1):
        v += [box(40 + i * 82, 40 + p * 760, 60, 620, B[p]) for i in range(len(MODES))]
        for i, m in enumerate(MODES):
            for r in range(6):
                x, y = 45 + i * 82, 90 + r * 90 + p * 760; b = dict(size=36.0, min_size=1.0, **({4: dict(mode=1, tip=1, spacing=.04, along=0.0)}.get(r, {})), **(dict(blend=m) if m and r != 3 else {})); more = {}
                if r == 2: v.append(box(x, y - 18, 50, 36, S[p], **(dict(mix=m) if m else {}))); continue
                if r == 3: b.update(mode=4, dab=dict(main=dict(spacing=.04, flow=1.0, contrast=0.0), ps=dict(a=dict(hard=1.0)), p_grain=0.0, blend=m))
                if r == 1: more = dict(atop=True)
                if r == 5: more = dict(area=[[at(x, y - 30), at(x + 50, y - 30), at(x + 50, y + 30), at(x, y + 30)]])
                v.append(dict(paths=[dict(a=[corner(x + 5, y), corner(x + 45, y)])], fill=False, stroke=True, sc=ink(S[p]), brush=b, **more))
    T = tempfile.mkdtemp(); os.mkdir(T + '/d'); P = shown or f'{folder}/mixes.png'
    with open(T + '/d/autosave.slop', 'w') as f: json.dump(dict(v=1, doc=dict(layers=[dict(name='One', items=list(range(len(v))))], w=2400.0, h=1600.0, paper=0.0), shapes=v, areas=[]), f)
    with open(T + '/s', 'w') as f: f.write('wait 5000\n' + show(P))
    env = dict(os.environ, HOME=T, DS_DATA=T + '/d', DS_SIZE='1280x800' if sys.platform == 'darwin' else '1280x800x1', DS_SCRIPT=T + '/s', LIBGL_ALWAYS_SOFTWARE='1', MESA_SHADER_CACHE_DIR='/tmp/random-shaders')
    if not shown: subprocess.run([program], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=200)
    shutil.rmtree(T, ignore_errors=True)
    im = Image.open(P).convert('RGB'); x = im.load(); far = lambda q, w: max(abs(a - b) for a, b in zip(q, w)); byte = lambda c: [round(255 * u) for u in c]
    # Where the drawing lies on the screen, by the first bars of either colour.
    on = [[(i, j) for j in range(im.size[1]) for i in range(im.size[0]) if far(x[i, j], byte(B[p])) < 2] for p in (0, 1)]; l, t = min(q[0] for q in on[0]), min(q[1] for q in on[0]); k = (max(q[1] for q in on[1]) + 1 - t) / 1380; g = (max(q[0] for q in on[0]) + 1 - l) / 2274; bad, lines = [], 0
    for p in (0, 1):
        for i, m in enumerate(MODES):
            for r in range(6):
                q = x[int(l + (i * 82 + 30) * g), int(t + (50 + r * 90 + p * 760) * k)]; w = byte(mixed(B[p], S[p], m))
                if far(q, w) > 3: bad.append(f'mode {m} on {("a line", "a line inside", "a fill", "dabs", "stamps", "a line in an area")[r]}: {q}, not {tuple(w)}')
                lines += sum(far(x[a, b], byte(B[p])) > 2 for b in range(int(t + (r * 90 + p * 760 + 8) * k), int(t + (r * 90 + p * 760 + 26) * k)) for a in range(int(l + i * 82 * g) + 3, int(l + (i * 82 + 60) * g) - 3))
    print('\n'.join(bad[:20] + [f'blend modes: {len(bad)} of {len(MODES) * 12} wrong, {lines} dots beside them changed' if bad or lines else 'blend modes: right']), flush=True); return bool(bad or lines)

def seen_through_drawing():
    """A page without a background, a bar, and over it a layer for each blend mode, half on the bar and half on nothing."""
    S, B = (.85, .35, .2), (.2, .7, .9); at = lambda x, y: dict(x=x, y=y); corner = lambda x, y: dict(p=at(x, y), i=at(x, y), o=at(x, y), smooth=False, w=1.0); ink = lambda c: dict(r=c[0], g=c[1], b=c[2], a=1.0)
    box = lambda x, y, w, h, c: dict(paths=[dict(a=[corner(x, y), corner(x + w, y), corner(x + w, y + h), corner(x, y + h)], closed=True)], fill=True, stroke=False, fc=ink(c)); v = []; L = [dict(name='Below', items=[], tex=0)]; places = []
    for i, m in enumerate(m for m in MODES if m != 16): # that one is only for brushes
        x, y = 60 + (i % 7) * 330, 60 + (i // 7) * 380; v += [box(x, y + 170, 280, 120, B), box(x + 60, y, 150, 330, S)]; L[0]['items'].append(len(v) - 2); L.append(dict(name=f'M{m}', items=[len(v) - 1], blend=m, tex=i + 1)); places.append((m, (x + 135, y + 80), S, (x + 135, y + 230), mixed(B, S, m)))
    return dict(v=1, doc=dict(layers=L, w=2400.0, h=1600.0, paper=0.0, clear=True), shapes=v, areas=[]), places
def seen_through(program, folder, shown=None):
    """Where nothing lies under a layer it is what it is, in whatever way it mixes: the grey and white squares are no paint. They were mixed with, and the page looked quite unlike the exported picture."""
    import json
    d, places = seen_through_drawing(); P = shown or f'{folder}/seen-through.png'
    if not shown:
        T = tempfile.mkdtemp(); os.mkdir(T + '/d')
        with open(T + '/d/autosave.slop', 'w') as f: json.dump(d, f)
        with open(T + '/s', 'w') as f: f.write('wait 5000\n' + show(P))
        env = dict(os.environ, HOME=T, DS_DATA=T + '/d', DS_SIZE='1280x800' if sys.platform == 'darwin' else '1280x800x1', DS_SCRIPT=T + '/s', LIBGL_ALWAYS_SOFTWARE='1', MESA_SHADER_CACHE_DIR='/tmp/random-shaders')
        subprocess.run([program], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=200); shutil.rmtree(T, ignore_errors=True)
    im = Image.open(P).convert('RGB'); x = im.load(); bar = [round(255 * c) for c in (.2, .7, .9)]; on = [(i, j) for j in range(im.size[1]) for i in range(im.size[0]) if max(abs(a - b) for a, b in zip(x[i, j], bar)) < 2]
    if not on: print('see-through page: the bar is not there', flush=True); return True
    # The first bar begins at 60, 230; the last one ends at 2320, 1490.
    l, t = min(q[0] for q in on), min(q[1] for q in on); k = (max(q[0] for q in on) + 1 - l) / 2260; bad = []
    for m, a, s, b, w in places:
        for (u, v), c, what in ((a, s, 'over nothing'), (b, w, 'over paint')):
            q = x[int(l + (u - 60) * k), int(t + (v - 230) * k)]; z = [round(255 * i) for i in c]
            if max(abs(i - j) for i, j in zip(q, z)) > 3: bad.append(f'mode {m} {what}: {q}, not {tuple(z)}')
    print('\n'.join(bad[:12] + [f'see-through page: {len(bad)} of {2 * len(places)} wrong']) if bad else 'see-through page: right', flush=True); return bool(bad)

def sessions(seeds, steps):
    """Sessions one after the other in the same app, the lines of one script: each begins with a new drawing. Its pictures are NUMBER-screen and so on."""
    import robot_gifts
    # It answers questions for a file itself, with what it is handed here: no window of the system opens, which on a tablet would lie over the app.
    o = [f'99 0 0 0 0 0 0 {ROBOT + 9}', 'wait 100'] + robot_gifts.lines(random.Random(1), ROBOT)
    if HOST not in ('mac', 'darwin'): W, H, K = (SIZE + 'x1').split('x')[:3]; o += [f'size {int(W) - 64} {int(H) - 48} {K}', 'wait 1500', f'size {W} {H} {K}', 'wait 500'] # the page lies elsewhere after the first time the window changes: what was seen before that could not be compared
    for s in seeds:
        v = f'99 0 0 0 0 0 0 {ROBOT + 5}\nwait 300\n99 0 0 0 0 0 0 {ROBOT + 7}\nwait 300\nstat session-{s}\n' + script(s, steps).replace('wait 1500', 'wait 300', 1) + checks(str(s))
        o += [l for l in fit(v).split('\n') if l]
    return o
def layered(seeds, steps):
    """Sessions with 10 to 30 layers, zooming, hiding, undo, blending, clipping and live water. After every few things the page as it shows is compared with the same painted from nothing: NUMBER-K-a and NUMBER-K-b."""
    W, H, K = (SIZE + 'x1').split('x')[:3]; o = [f'99 0 0 0 0 0 0 {ROBOT + 9}', 'wait 100']; c = lambda n, w=40: o.extend([f'99 0 0 0 0 0 0 {ROBOT + n}', f'wait {w}'])
    for s in seeds:
        R = random.Random(s); c(5, 200); c(7, 200); o.append(f'stat session-{s}')
        for _ in range(R.randint(7, 20)): c(LAYER + 24 * R.randrange(40000) + R.randrange(5))
        for k in range(steps):
            for _ in range(R.randint(1, 5)):
                if R.random() < .6:
                    a, b = ((R.uniform(170, 1110), R.uniform(100, 740)) for _ in range(2)); n = R.randint(3, 25); o.append(f'1 1 7 0 {a[0]:.1f} {a[1]:.1f} .4')
                    o.extend(f'2 1 7 0 {a[0] + (b[0] - a[0]) * i / n:.1f} {a[1] + (b[1] - a[1]) * i / n + 40 * math.sin(i / 5):.1f} {.3 + .5 * abs(math.sin(i / 7)):.2f}' for i in range(1, n + 1)); o.extend([f'3 1 7 0 {b[0]:.1f} {b[1]:.1f} 0', f'wait {R.choice([0, 30, 200])}'])
                else: c(LAYER + 24 * R.randrange(40000) + R.randrange(24), R.choice([0, 20, 200]))
            # While the water still runs on one side it is another picture a moment later: it gets the time to stop.
            c(23, 3500 if SLOW else 9000); o.append(f'snap {s}-{k}-a.png')
            o.extend(['anew 500'] if HOST == 'mac' else ['wait 100'] if HOST == 'darwin' else [f'size {int(W) - 64} {int(H) - 48} {K}', 'wait 300', f'size {W} {H} {K}', 'wait 50'])
            c(24, 2500 if SLOW else 6000); o.append(f'snap {s}-{k}-b.png'); c(6, 20); c(25, 20)
    return [l for l in fit('\n'.join(o)).split('\n') if l]
def many(seeds, steps):
    """The same for the tools that play one script (mp.sh, gb.sh, real.sh): a shell script that says what is played, and `snap NAME` between."""
    out, run = [], []
    def flush():
        if run: out.append("cat <<'ROBOT'\n" + '\n'.join(run) + '\nROBOT'); run.clear()
    for l in (layered if os.environ.get('LAYERS') else sessions)(seeds, steps):
        if l.startswith('snap '): flush(); out.append('snap ' + l[5:].removesuffix('.png'))
        else: run.append(l)
    flush(); return '\n'.join(out) + '\n'
def played(program, folder, seeds, steps):
    """Plays them in this app, here, and says what is wrong: for the automatic builds of every system. On Windows PROGRAM is the copy that listens to scripts."""
    os.makedirs(folder, exist_ok=True); T = tempfile.mkdtemp(); os.mkdir(T + '/data'); F = folder.replace('\\', '/')
    with open(T + '/s', 'w', newline='\n') as f: f.write('wait 2500\n' + '\n'.join(l if not l.startswith('snap ') else f'snap {F}/{l[5:]}' for l in (layered if os.environ.get('LAYERS') else sessions)(seeds, steps)) + '\nwait 500\n')
    env = dict(os.environ, HOME=T, DS_DATA=T.replace('\\', '/') + '/data', DS_SIZE=SIZE, DS_SCRIPT=T.replace('\\', '/') + '/s', LIBGL_ALWAYS_SOFTWARE='1', MESA_SHADER_CACHE_DIR='/tmp/random-shaders'); ended = 0
    own = program + '.log' # the one for Windows writes beside itself
    if os.path.exists(own): os.remove(own)
    with open(f'{folder}/log.txt', 'w') as log:
        try: ended = subprocess.run([program], env=env, stdout=log, stderr=subprocess.STDOUT, timeout=float(os.environ.get('LONGEST', 480))).returncode
        except subprocess.TimeoutExpired: ended = None
    if os.path.exists(own):
        with open(f'{folder}/log.txt', 'a') as log: log.write(open(own, errors='replace').read())
    for n in os.listdir(T + '/data'):
        if n.startswith('session-'): shutil.copy(f'{T}/data/{n}', folder)
    shutil.rmtree(T, ignore_errors=True)
    # Out of time: only the sessions that came to their end say something. A slow computer is no fault of the app, one that plays none of them is.
    done = [s for s in seeds if ended == 0 or os.path.exists(f'{folder}/{s}-again.png') or os.path.exists(f'{folder}/{s}-0-b.png')]
    if ended is None: print(f'out of time after {len(done)} of {len(seeds)} sessions')
    elif ended: print(f'THE APP ENDED with {ended}'); print(''.join(open(f'{folder}/log.txt', errors='replace').readlines()[-30:]))
    return 1 if judged(folder, done) or ended or not done else 0
def unlike(p, q):
    """How much two pictures of the whole screen differ: nothing when one can't see it."""
    a, b = Image.open(p).convert('RGB'), Image.open(q).convert('RGB')
    d = ImageChops.difference(a, b).convert('L'); h = d.histogram(); much, some = sum(h[41:]), sum(h[9:]); e = d.filter(ImageFilter.BoxBlur(1)).histogram()
    if much <= 12 and some <= 600 or some <= 5000 and sum(e[9:]) < some * .9 and sum(e[25:]) <= max(40, some * .08): return None
    return f'{some} dots, {much} of them clearly, at {d.point(lambda v: 255 if v > 8 else 0).getbbox()}'
def judged_layers(folder, seeds):
    bad = there = 0
    for s in seeds:
        v = []
        for n in sorted((n for n in os.listdir(folder) if n.startswith(f'{s}-') and n.endswith('-a.png')), key=lambda n: int(n.split('-')[1])):
            p = f'{folder}/{n}'; q = p[:-5] + 'b.png'
            if not os.path.exists(q): continue
            there += 1; w = unlike(p, q)
            # Single dots where rough strokes cross are how edges are laid, and nothing one can see: a little blurred they are gone.
            if w and sum(ImageChops.difference(Image.open(p).convert('RGB').filter(ImageFilter.BoxBlur(3)), Image.open(q).convert('RGB').filter(ImageFilter.BoxBlur(3))).convert('L').histogram()[21:]) < 60: w = None
            if w: v.append(f'look {n.split("-")[1]}: {w}')
        print(f'{s}: ' + ('\n    '.join(v) if v else 'right'), flush=True); bad += bool(v)
    log = open(f'{folder}/log.txt', errors='replace').read() if os.path.exists(f'{folder}/log.txt') else ''
    for l in sorted({'WRONG' + l.split('WRONG', 1)[1][:200] for l in log.split('\n') if 'WRONG' in l})[:12]: print('  ', l)
    print(f'{there} looks'); return bad + (there == 0)
def sent(program, folder, seed, steps):
    """A session, and then every export of what is there: the PNG beside the page, all others beside the PNG, and the drawing and the SVG opened in the app again. Needs pdftoppm and rsvg-convert."""
    T = tempfile.mkdtemp(); K = T + '/d/kept'; os.makedirs(K); open(K + '/all', 'w').close(); O = f'{folder}/{seed}'; c = lambda n, w: f'99 0 0 0 0 0 0 {ROBOT + n}\nwait {w}\n'; out = []
    def play(name, s, *more):
        with open(f'{O}-{name}.txt', 'w') as f: f.write(s)
        env = dict(os.environ, HOME=T, DS_DATA=T + '/d', DS_SIZE='1280x800x1', DS_SCRIPT=f'{O}-{name}.txt', DS_DIALOG=T + '/place.svg', LIBGL_ALWAYS_SOFTWARE='1', MESA_SHADER_CACHE_DIR='/tmp/random-shaders')
        with open(f'{O}-{name}.log', 'w') as log: return subprocess.run([program, *more], env=env, stdout=log, stderr=subprocess.STDOUT, timeout=float(os.environ.get('LONGEST', 600))).returncode
    try:
        with open(T + '/place.svg', 'w') as f: f.write(SVG)
        r = play('screen', script(seed, steps) + show(f'{O}-screen.png') + c(KEEP + seed, 500) + ''.join(c(k, 20) for k in range(10, 18)) + 'wait 250000\n')
        if r: return [f'ended with {r}']
        out += ['WRONG' + l.split('WRONG', 1)[1][:200].strip() for l in open(f'{O}-screen.log', errors='replace') if 'WRONG' in l]
        for n in os.listdir(K):
            if n != 'all': shutil.copy(f'{K}/{n}', f'{O}-export.{n.split("-export.")[1]}')
        if os.path.exists(T + '/d/autosave.slop'): shutil.copy(T + '/d/autosave.slop', O + '.slop')
        X = lambda e: f'{O}-export.{e}'; gone = [e for e in ('png', 'jpg', 'svg', 'pdf', 'ai', 'look.ai', 'slop', 'psd') if not os.path.exists(X(e))]
        if gone: return out + ['no export ' + ' '.join(gone)]
        png = Image.open(X('png')).convert('RGB'); W, H = png.size
        def beside(name, im, much=.0006, n=3, far=24):
            im = im.convert('RGB'); im = im if im.size == (W, H) else im.resize((W, H), Image.BOX); d = ImageChops.difference(png.filter(ImageFilter.BoxBlur(n)), im.filter(ImageFilter.BoxBlur(n))).convert('L'); k = sum(d.histogram()[far + 1:])
            if k > W * H * much: out.append(f'{name}: {k} of {W * H} dots are not as in the PNG, at {d.point(lambda v: 255 if v > far else 0).getbbox()}'); im.resize((W // 2, H // 2)).save(f'{O}-as-{name}.png')
        beside('jpg', Image.open(X('jpg'))); beside('psd', Image.open(X('psd')))
        for e in ('pdf', 'ai', 'look.ai'):
            if subprocess.run(['pdftoppm', '-png', '-singlefile', '-scale-to-x', str(W), '-scale-to-y', str(H), X(e), f'{T}/{e}'], capture_output=True).returncode: out.append(f'{e}: can not be read'); continue
            if e != 'ai': beside(e, Image.open(f'{T}/{e}.png'), .002) # for Illustrator the strokes are lines one can go on with, without what the brush makes of them
        if subprocess.run(['rsvg-convert', '--unlimited', '-w', str(W), '-h', str(H), '-b', 'white', '-o', T + '/svg.png', X('svg')], capture_output=True).returncode: out.append('svg: can not be read')
        else: beside('svg', Image.open(T + '/svg.png'))
        # The drawing that was sent out, opened in an app that never saw it.
        shutil.rmtree(T + '/d'); os.makedirs(K); open(K + '/all', 'w').close(); shutil.copy(X('slop'), T + '/d/autosave.slop')
        r = play('slop', 'wait 6000\n' + show(f'{O}-slop.png') + c(KEEP + seed, 500) + c(10, 60000))
        if r: out.append(f'slop: ended with {r}')
        elif os.path.exists(f'{K}/{seed}-export.png'): beside('slop', Image.open(f'{K}/{seed}-export.png'), .00005, 1)
        else: out.append('slop: no picture')
        a, b = (Image.open(f'{O}-{n}.png').convert('RGB').crop((160, 112, 1140, 744)) for n in ('screen', 'slop')); d = ImageChops.difference(a, b).convert('L').filter(ImageFilter.BoxBlur(1)).histogram()
        if sum(d[25:]) > 150: out.append(f'the page is another one in the drawing that was sent out: {sum(d[25:])} dots')
        # The page beside the picture of it: where the page lies is where the empty one is.
        z = png.resize((1034, round(1034 * H / W)), Image.BOX); s_ = Image.open(f'{O}-screen.png').convert('RGB'); x, y = 131, 83
        photo = json.load(open(O + '.slop')).get('doc', {}).get('photo', {}).get('file') if os.path.exists(O + '.slop') else ''
        if abs(W / H - 1.5) < .01 and not photo: q = s_.crop((x, y, x + 1034, y + 689)); q2 = z.resize((1034, 689)); d = ImageChops.difference(q.filter(ImageFilter.BoxBlur(9)), q2.filter(ImageFilter.BoxBlur(9))).convert('L').crop((20, 20, 1014, 640)); k = sum(d.histogram()[25:])
        else: k = 0
        if k > 900: out.append(f'the page is not as in the PNG: {k} dots at {d.point(lambda v: 255 if v > 24 else 0).getbbox()}')
        return out
    except subprocess.TimeoutExpired: return ['too long']
    finally: shutil.rmtree(T, ignore_errors=True)
def gone(program, folder, seed):
    """The graphics are taken away in the middle of a stroke, of any brush, a smudge or an eraser. What is opened after that has to be what somebody has who lifted the pen at that very place."""
    R = random.Random(seed); hand = lambda k: f'99 0 0 0 0 0 0 {ROBOT + HAND + 8 * R.randrange(400000) + k}\nwait 60'; o = ['wait 1000']; n = R.randint(3, 6)
    for i in range(n):
        o.append(hand(R.choice([0, 0, 1])) if i < 3 or R.random() < .5 else '5 0 0 0 0 0 0 83\n6 0 0 0 0 0 0 83\nwait 60' if R.random() < .7 else hand(2)); a, b = ((R.uniform(200, 1080), R.uniform(120, 700)) for _ in 'ab'); m = R.randint(12, 40)
        o.append(f'1 1 7 0 {a[0]:.0f} {a[1]:.0f} .5'); last = R.randint(6, m - 2) if i == n - 1 else m - 1
        o.extend(f'2 1 7 0 {a[0] + (b[0] - a[0]) * k / m:.1f} {a[1] + (b[1] - a[1]) * k / m + 30 * math.sin(k / 5):.1f} .6' for k in range(1, last + 1)); at = o[-1].split()
        if i < n - 1: o.append(f'3 1 7 0 {at[4]} {at[5]} 0\nwait {R.choice([0, 100, 900])}')
    out = {}
    for name, end in ('gone', 'lost'), ('lifted', f'3 1 7 0 {at[4]} {at[5]} 0\nwait 3000'):
        T = tempfile.mkdtemp(); os.mkdir(T + '/d')
        for part, s in ('a', '\n'.join(o + [end]) + '\n'), ('b', 'wait 3000\n' + show(f'{folder}/{seed}-{name}.png')):
            with open(T + '/s', 'w') as f: f.write(s)
            env = dict(os.environ, HOME=T, DS_DATA=T + '/d', DS_SIZE='1280x800x1', DS_SCRIPT=T + '/s', LIBGL_ALWAYS_SOFTWARE='1', MESA_SHADER_CACHE_DIR='/tmp/random-shaders')
            with open(f'{folder}/{seed}-{name}-{part}.log', 'w') as log: r = subprocess.run([program], env=env, stdout=log, stderr=subprocess.STDOUT, timeout=300).returncode
            if r: return f'ended with {r} ({name}, {part})'
        try: d = json.load(open(T + '/d/autosave.slop')); out[name] = sum(len(l['items']) for l in d['doc']['layers'])
        except (OSError, ValueError): return f'no drawing ({name})'
        shutil.rmtree(T, ignore_errors=True)
    if 'device lost' not in open(f'{folder}/{seed}-gone-a.log').read(): return 'the graphics were not taken away'
    a, b = (Image.open(f'{folder}/{seed}-{k}.png').convert('RGB').crop((160, 112, 1140, 744)) for k in ('gone', 'lifted')); d = ImageChops.difference(a, b).convert('L').filter(ImageFilter.BoxBlur(1)); k = sum(d.histogram()[25:])
    if out['gone'] != out['lifted']: return f'{out["gone"]} strokes, not {out["lifted"]}'
    return f'{k} dots are not the same, at {d.point(lambda v: 255 if v > 24 else 0).getbbox()}' if k > 200 else None
def exported(screen, begin, export):
    """The page on the screen beside the exported picture, both a little blurred: how large a part is clearly another. begin: the empty page, to see where it lies."""
    a = Image.open(screen).convert('RGB'); page = Image.open(begin).convert('L').point(lambda v: 255 if v > 240 else 0); w, h = page.size
    # Where most of a row or a column is light: a button in the corner is light too.
    wide = page.resize((w, 1), Image.BOX).point(lambda v: 255 if v > 100 else 0).getbbox(); high = page.resize((1, h), Image.BOX).point(lambda v: 255 if v > 100 else 0).getbbox()
    if not wide or not high: return None
    box = (wide[0], high[1], wide[2], high[3])
    full = Image.open(export).size
    if abs((box[2] - box[0]) / (box[3] - box[1]) - full[0] / full[1]) > .02: return None # the page was not empty, or something lay over it: nobody knows where it is
    sheet = Image.open(export)
    if sheet.mode == 'RGBA' and sheet.getchannel('A').getextrema()[0] < 250: return None # a page one can see through shows squares on the screen, and layers mix with those
    a = a.crop(box); b = Image.open(export).convert('RGB').resize(a.size, Image.BOX); n = max(4, a.size[0] // 110) # wide enough for a coarse grain, which falls on other dots at another size
    d = ImageChops.difference(a.filter(ImageFilter.BoxBlur(n)), b.filter(ImageFilter.BoxBlur(n))).convert('L'); far = sum(d.histogram()[35:]) # coarse grain alone never gets there, paint that is missing does at once
    return f'{far} dots at {d.point(lambda v: 255 if v > 34 else 0).getbbox()}' if far > a.size[0] * a.size[1] * .0001 else None
def judged(folder, seeds):
    if os.environ.get('LAYERS'): return judged_layers(folder, seeds)
    """What is wrong with the sessions of many(), from their pictures and the log."""
    bad = 0; log = open(f'{folder}/log.txt', errors='replace').read() if os.path.exists(f'{folder}/log.txt') else ''; at = 'before'; told = {}
    for l in log.split('\n'):
        if 'session-' in l: at = l.split('session-')[1].split(':')[0].split()[0]
        elif 'WRONG' in l: told.setdefault(at, []).append('WRONG' + l.split('WRONG', 1)[1][:600])
    for s in map(str, seeds):
        v = [l for l in told.get(s, [])]; P = lambda n: f'{folder}/{s}-{n}.png'
        for n, what in (('anew', 'is not what it is painted from nothing'), ('redone', 'is not what it is undone and done again'), ('again', 'is not what it is opened again')):
            if not os.path.exists(P('screen')) or not os.path.exists(P(n)): v.append(f'no picture ({n})'); continue
            w = unlike(P('screen'), P(n))
            if w: v.append(f'the screen {what}: {w}')
        if all(os.path.exists(P(n)) for n in ('screen', 'begin', 'export')):
            w = exported(P('screen'), P('begin'), P('export'))
            if w: v.append(f'the screen is not what is exported: {w}')
        print(f'{s}: ' + ('\n    '.join(v) if v else 'right'), flush=True); bad += bool(v)
    return bad

if __name__ == '__main__':
    if sys.argv[1] == 'many': print(many(map(int, sys.argv[2:]), int(os.environ.get('STEPS', 30))), end=''); sys.exit()
    if sys.argv[1] == 'play': sys.exit(played(os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3]), list(map(int, sys.argv[4:])), int(os.environ.get('STEPS', 20))))
    if sys.argv[1] == 'tablet': # what an Android tablet plays: places count in a view 2224 wide, whatever it is
        w, h, k = SIZE.split('x'); o = [f'size {w} {h} {k}', 'wait 2500']
        for l in sessions(list(map(int, sys.argv[2:])), int(os.environ.get('STEPS', 8))):
            q = l.split()
            if len(q) >= 7 and q[0].isdigit(): q[4], q[5] = (f'{float(v) * 2224 / float(w):.2f}' for v in q[4:6]); l = ' '.join(q)
            o.append(l)
        print('\n'.join(o)); sys.exit()
    if sys.argv[1] == 'gone': # the graphics are taken away in the middle of a stroke
        os.makedirs(sys.argv[3], exist_ok=True); bad = 0
        with cf.ThreadPoolExecutor(int(os.environ.get('JOBS', 2))) as x:
            for s, f in [(s, x.submit(gone, os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3]), int(s))) for s in sys.argv[4:]]: print(f'{s}: {f.result() or "right"}', flush=True); bad += bool(f.result())
        sys.exit(bad > 0)
    if sys.argv[1] == 'sent': # every export of a few sessions
        os.makedirs(sys.argv[3], exist_ok=True); bad = 0
        with cf.ThreadPoolExecutor(int(os.environ.get('JOBS', 2))) as x:
            for s, f in [(s, x.submit(sent, os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3]), int(s), int(os.environ.get('STEPS', 10)))) for s in sys.argv[4:]]: v = f.result(); print(f'{s}: ' + ('\n    '.join(v) or 'right'), flush=True); bad += bool(v) and v != ['too long']
        sys.exit(bad > 0)
    if sys.argv[1] == 'judge': sys.exit(judged(sys.argv[2], sys.argv[3:]) > 0)
    program, folder = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]); os.makedirs(folder, exist_ok=True); bad = 1 if fills(program, folder) else 0
    if holes(program, folder): bad = 1
    if held(program, folder): bad = 1
    if mixes(program, folder): bad = 1
    if grained(program, folder): bad = 1
    if holed(program, folder): bad = 1
    if seen_through(program, folder): bad = 1
    if sys.platform == 'darwin' and ran(program, folder): bad = 1
    if sys.platform == 'darwin' and hidden(program, folder): bad = 1
    wrong = one(program, folder, 'smudges', 0, smudges(), 20)[1]; print('smudges on smudges:', wrong or 'right', flush=True); bad = 1 if wrong and wrong != 'too long' else bad
    hung = 0
    with cf.ThreadPoolExecutor(int(os.environ.get('JOBS', 2))) as x:
        for f in cf.as_completed([x.submit(one, program, folder, int(s), int(os.environ.get('STEPS', 30))) for s in sys.argv[3:]]):
            seed, wrong, took = f.result(); print(f'{seed}: {wrong or "the same"}, {took:.0f} s', flush=True)
            hung += wrong == 'graphics hung'
            if wrong and wrong not in ('too long', 'graphics hung'): bad = 1 # a slow computer is no fault of the app
            elif not wrong and not os.environ.get('KEEP'):
                for n in os.listdir(folder):
                    if n.startswith(f'{seed}-') or n == f'{seed}.slop': os.remove(f'{folder}/{n}')
    sys.exit(1 if bad or hung * 2 > len(sys.argv[3:]) else 0) # when most of them hang it may be the app after all
