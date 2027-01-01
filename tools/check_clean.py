#!/usr/bin/env python3
"""check_clean.py GAMEFILES: refuses game data in this repository, as bytes or written as numbers. GAMEFILES: a folder with your own
unpacked game files. Without it only forbidden kinds of files are looked for."""
import os, re, sys
N = 20
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
game, bad = {}, 0
for r, _, fs in os.walk(sys.argv[1]) if len(sys.argv) > 1 else ():
    for f in fs:
        d = open(os.path.join(r, f), 'rb').read()
        for i in range(0, len(d) - N + 1, 4):          # every fourth place is enough for N + 3 bytes in a row
            k = d[i:i + N]
            if len(set(k)) > 9: game.setdefault(k, f)
def look(b, what):
    global bad
    hit = next((game[b[i:i + N]] for i in range(len(b) - N + 1) if b[i:i + N] in game), None) if game else None
    if hit: print('game bytes from', hit, 'in', what); bad += 1
SKIP = {'.git', '.godot', 'bin', 'build', 'out', 'obj-linux', 'obj-windows', 'build-linux', 'build-windows', 'src', 'scons-env', 'godot-4.8-stable', '__pycache__'}
def recipe(t):
    """The table for the CD version: no list of numbers in it may be anything but addresses, or longer than one of them."""
    global bad
    b = bytes(int(x) for x in re.findall(r'\d+', t[t.index('table[] = {') + 11:])); at = all = 0
    def number():
        nonlocal at
        v = s = 0
        while True:
            c = b[at]; at += 1; v |= (c & 127) << s; s += 7
            if c < 128: return v
    while at < len(b):
        n = number(); kind, n = n & 3, n // 4
        if kind == 0:
            number()
            for _ in range(number()): number(); at += 1
        elif kind == 1:
            x = b[at:at + n]; at += n; all += n
            near = max((sum(any(abs(l[i] - w) < 0x300 for w in l[max(0, i - 3):i] + l[i + 1:i + 4]) for i in range(len(l))) / len(l)
                        for l in ([x[i] | x[i + 1] << 8 for i in range(s, n - 1, 2)] for s in (0, 1)) if l), default=1)
            if n > 64 or n >= 10 and near < .7: print('not addresses in cdrecipe.inc:', x.hex()); bad += 1
        elif kind == 3: number()
    if all > 4000: print('too many numbers in cdrecipe.inc:', all); bad += 1
for r, ds, fs in os.walk('.'):
    ds[:] = [d for d in ds if os.path.join(r, d) != './deps' and os.path.join(r, d) != './tools/godot' and (d not in SKIP or 'ymfm' in r)]
    for f in fs:
        p = os.path.join(r, f)
        if re.search(r'\.(d88|hdm|fdi|xdf|cue|iso|chd|klb|khd|exe|dll|so|bps|tsv|b3save|st|mem|lst|asm)$', f, re.I):
            print('forbidden kind', p); bad += 1; continue
        d = open(p, 'rb').read(); look(d, p)
        if f == 'cdrecipe.inc': recipe(d.decode()); continue
        if not f.endswith(('.cpp', '.h', '.c', '.inc', '.in', '.gd', '.py')): continue
        t = re.sub(r'//[^\n]*', '', d.decode('utf-8', 'replace'))
        for m in re.finditer(r'(?:(?:0x[0-9a-fA-F]+|\d+)\s*,\s*){15,}(?:0x[0-9a-fA-F]+|\d+)', t):
            v = [int(x, 0) if x[:2] == '0x' else int(x) for x in re.findall(r'0x[0-9a-fA-F]+|\d+', m[0])]
            if any(b - a != 1 for a, b in zip(v, v[1:])) and max(v) < 256: look(bytes(v), f'{p}, line {t.count(chr(10), 0, m.start()) + 1}')
print('clean' if not bad else f'{bad} problems'); sys.exit(bad > 0)
