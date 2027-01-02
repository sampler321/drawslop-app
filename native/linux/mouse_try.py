#!/usr/bin/env python3
"""mouse_try.py : a mouse for a Wayland desktop without one (sway and others that know wlr-virtual-pointer). Lines on its input: "to X Y", "down", "up", "wheel N", "gone" (unplugged). Says "ready" when it is there."""
import os, socket, struct, sys, time
s = socket.socket(socket.AF_UNIX); s.connect(os.path.join(os.environ['XDG_RUNTIME_DIR'], os.environ['WAYLAND_DISPLAY']))
def say(o, op, *a):
    b = b''
    for v in a:
        if isinstance(v, str): t = v.encode() + b'\0'; b += struct.pack('<I', len(t)) + t + b'\0' * (-len(t) % 4)
        else: b += struct.pack('<i' if v < 0 else '<I', v)
    s.sendall(struct.pack('<II', o, (8 + len(b)) << 16 | op) + b)
say(1, 1, 2); say(1, 0, 3) # the list of what there is, and a word when that was all
have = {}; buf = b''; done = False
while not done:
    buf += s.recv(65536)
    while len(buf) >= 8:
        o, w = struct.unpack('<II', buf[:8]); n = w >> 16
        if len(buf) < n: break
        b, buf = buf[8:n], buf[n:]
        if o == 2 and w & 65535 == 0: name, k = struct.unpack('<II', b[:8]); have[b[8:7 + k].decode()] = name
        if o == 3: done = True
M = 'zwlr_virtual_pointer_manager_v1'
if M not in have: sys.exit('this desktop takes no mouse made by a program')
say(2, 0, have[M], M, 1, 4); say(4, 0, 0, 5)
ms = lambda: int(time.monotonic() * 1000) & 0xffffffff
def move(x, y): say(5, 0, ms(), int(x * 256), int(y * 256)); say(5, 4)
at = None; print('ready', flush=True)
for l in sys.stdin:
    w = l.split()
    if w[0] == 'to':
        x, y = float(w[1]), float(w[2])
        if at is None: move(-20000, -20000); at = (0, 0)
        move(x - at[0], y - at[1]); at = (x, y)
    elif w[0] in ('down', 'up'):
        say(5, 2, ms(), 0x110, int(w[0] == 'down')); say(5, 4)
        if w[0] == 'up': at = None # the screens may have changed places since
    elif w[0] == 'wheel': say(5, 5, 0); say(5, 7, ms(), 0, int(w[1]) * 15 * 256, int(w[1])); say(5, 4)
    elif w[0] == 'gone': break
    time.sleep(.012)
