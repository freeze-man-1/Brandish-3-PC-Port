#!/usr/bin/env python3
"""make.py: draws the game's own icon, dot by dot on 64 x 64, and writes godot/icon.png, godot/icon.ico and the picture for the website.
Nothing in it is taken from the original game."""
import math, os, sys
from PIL import Image
N = 64
HERE = os.path.dirname(os.path.abspath(__file__))
GODOT = os.path.join(HERE, '..', '..', 'godot')
im = Image.new('RGBA', (N, N), (0, 0, 0, 0))
px = im.load()
def c(h): return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4)) + (255,)
def dot(x, y, h):
    if 0 <= x < N and 0 <= y < N: px[x, y] = c(h)
def box(x0, y0, x1, y1, h):
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1): dot(x, y, h)
def inside(x, y, edge, r):                     # a square with cut corners
    a, b = edge, N - 1 - edge
    return a <= x <= b and a <= y <= b and min(x - a, b - x) + min(y - a, b - y) >= r

GOLD = ['5a3410', '9c6420', 'd89c34', 'f8d870', 'fff4c0']
WALL = ['10142c', '1c2444', '2c3860', '40507c', '5c6c98']
# frame and wall
for y in range(N):
    for x in range(N):
        if not inside(x, y, 0, 5): continue
        if not inside(x, y, 1, 5): dot(x, y, '140c08')
        elif not inside(x, y, 2, 5): dot(x, y, GOLD[3] if x + y < N - 1 else GOLD[1])
        elif not inside(x, y, 3, 5): dot(x, y, GOLD[2] if x + y < N - 1 else GOLD[0])
        elif not inside(x, y, 4, 5): dot(x, y, '140c08')
        else:                                  # stones, lit from the door
            row = (y - 4) // 7
            col = (x + (6 if row % 2 else 0)) % 13
            line = (y - 4) % 7
            d = math.hypot(x - 31.5, (y - 34) * .9)
            light = 3 if d < 24 else 2 if d < 32 else 1
            dot(x, y, WALL[0] if line == 6 or col == 12 else WALL[light + 1] if line == 0 or col == 0 else WALL[light])
# the doorway: an arch of light stone, steps that go down into a glow
cx, top, r = 31.5, 27, 15
def door(x, y, r): return abs(x - cx) <= r and (y >= top or math.hypot(x - cx, y - top) <= r + .3)
for y in range(8, 60):
    for x in range(8, 56):
        if not inside(x, y, 4, 5): continue
        if door(x, y, r - 1):
            continue
        if door(x, y, r + 3):
            a = math.degrees(math.atan2(top - y, x - cx)) if y < top else -1
            seam = (int(a) % 30 < 4) if y < top else (y - top) % 8 == 7
            rim = not door(x, y, r + 2)
            dot(x, y, '141830' if rim else '584c50' if seam else 'c0a890' if x < cx else '8c7870')
STEPS = [(46, 'ffd070', 'c86820'), (51, 'e89038', '8c3c18'), (56, 'b05c28', '5c2414')]
for y in range(8, 60):
    for x in range(8, 56):
        if not inside(x, y, 4, 5) or not door(x, y, r - 1): continue
        d = math.hypot((x - cx) * 1.1, y - 40)
        h = 'ffe898' if d < 6 else 'ffb848' if d < 10 else 'e87828' if d < 14 else 'a83c1c' if d < 19 else '5c1c1c' if d < 25 else '2c1018'
        dot(x, y, h)
for i, (y0, lit, dark) in enumerate(STEPS):
    half = 9 + i * 2
    for x in range(int(cx - half), int(cx + half) + 2):
        for y in range(y0, y0 + 5):
            if inside(x, y, 4, 5) and door(x, y, r - 1): dot(x, y, lit if y < y0 + 2 else dark)
# the sword, held up before it
def sword():
    s = {}
    def put(x, y, h): s[(x, y)] = h
    for y in range(7, 42):                     # blade
        w = 3 if y > 12 else max(0, (y - 7) // 2 + 1)
        w = min(w, 3)
        for x in range(32 - w, 32 + w):
            k = x - 32
            put(x, y, 'f8fcff' if k == -1 else 'd0e0f0' if k < -1 else '7c94bc' if k == 0 else '50688c')
    for y in range(42, 46):                    # guard
        for x in range(21, 43):
            if y in (42, 45) and x in (21, 42): continue
            put(x, y, GOLD[4] if y == 42 else GOLD[3] if y == 43 else GOLD[2] if y == 44 else GOLD[1])
    for y in range(40, 43):
        for x in (20, 21, 42, 43): put(x, y, GOLD[3] if x < 32 else GOLD[2])
    for y in range(46, 54):                    # grip
        for x in range(30, 34): put(x, y, ('a83028' if x < 32 else '6c1820') if (y + (x - 30) // 2) % 3 else '3c0c14')
    for y in range(54, 59):                    # pommel with a blue stone
        for x in range(28, 36):
            if math.hypot(x - 31.5, (y - 56) * 1.3) <= 4: put(x, y, GOLD[3] if x < 31 else GOLD[1])
    for p in ((31, 55), (32, 55), (31, 56), (32, 56), (31, 57), (32, 57)): put(*p, '48b8f8' if p[1] == 55 else '1858b0')
    for p in ((31, 43), (32, 43), (31, 44), (32, 44)): put(*p, 'f84838' if p[1] == 43 else 'a01820')
    return s
s = sword()
for (x, y) in s:                               # a dark line around it
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            if (x + dx, y + dy) not in s: dot(x + dx, y + dy, '0c0814')
for (x, y), h in s.items(): dot(x, y, h)

def sized(n):
    if n >= N and n % N == 0: return im.resize((n, n), Image.NEAREST)
    return im.resize((N * 8, N * 8), Image.NEAREST).resize((n, n), Image.LANCZOS if n < N else Image.BOX)
if __name__ == '__main__':
    out = sys.argv[1] if len(sys.argv) > 1 else GODOT
    sized(256).save(os.path.join(out, 'icon.png'))
    sizes = [256, 128, 64, 48, 32, 24, 16]
    sized(256).save(os.path.join(out, 'icon.ico'), sizes=[(n, n) for n in sizes], append_images=[sized(n) for n in sizes[1:]])
    sized(512).save(os.path.join(HERE if len(sys.argv) < 2 else out, 'brandish3-icon-512.png'))
