#!/usr/bin/env python3
"""cdrecipe.py CDFILES FLOPPYFILES READS OUT [PIECES]   writes OUT/cdrecipe.inc, cdsums.inc (for plugin/), cdpairs.inc (for repo/machine/); into PIECES what the pieces become.
CDFILES, FLOPPYFILES: the archives and their unpacked pieces as tools/unpieces writes them (ARCHIVE_MEMBER.n). READS: from tools/cdreads.

The CD version has the same program as the floppy disks, built once more: addresses moved. The C++ runs none of it. It looks up numbers
in it and knows the programs by their sums. So the table says where the pieces moved to and by how much single numbers differ. What the
floppy's program has of its own, three bytes in a row or more, is not in the table: it stays empty, except for lists of addresses and
single numbers that the C++ looks up."""
import collections, difflib, os, re, struct, sys, zlib
from multiprocessing import get_context
CD, FD, READS, OUT = sys.argv[1:5]
Short = 3

# data of other kinds in between: a shop's record (addresses), the word for a disk in a message
Data = (('MAP23', 0xC2C2, 0xC2C8), ('01MONS', 0xCC7F, 0xCCB1), ('BR3MAIN_BIOS', 0x287A, 0x2883))

def number(v):
    b = bytearray()
    while v > 127: b.append(v & 127 | 128); v >>= 7
    return bytes(b + bytes([v]))
signed = lambda v: number(v * 2 if v >= 0 else -v * 2 - 1)
read = lambda d, f: open(os.path.join(d, f), 'rb').read()
word = lambda b, i: b[i] | b[i + 1] << 8
def fnv(b):
    h = 2166136261
    for x in b: h = (h ^ x) * 16777619 & 0xffffffff
    return h
def origin(f): return 0xB700 if '_MAP' in f else 0xC700 if 'MONS_' in f else 0xD700 if '_PLY' in f else 0

def begins():
    """(place, sum of the first 8 bytes) of each routine the C++ stands for"""
    r = set()
    for p in ('draw/routines_draw.cpp', 'rules/routines.cpp'):
        s = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../repo', p)).read()
        r |= {(int(a, 16), int(b, 16)) for a, b in re.findall(r'(0x[0-9A-F]{4}), (0x[0-9A-F]{8})\b', s)}
        for a, *sums in re.findall(r'HERO\(\w+, (0x\w{4}), (0x\w{8}), (0x\w{8}), (0x\w{8})\)', s):
            r |= {(int(a, 16) + d, int(x, 16)) for d, x in zip((0, 0x2A, 0x83), sums)}
    return r

def ranges():
    s = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../repo/system/startup.cpp')).read()
    return [tuple(int(x, 16) for x in m) for m in re.findall(r'(0x[0-9A-F]{4}), (0x[0-9A-F]{4}), (0x[0-9A-F]{8})\}', s)]

def looked_up():
    r, now = {}, None
    for l in open(READS):
        a = l.split(None, 2)
        if a[0] == 'MAP': now = r.setdefault(a[1], [])
        else: now.append((a[0], int(a[1]), a[2].strip()))
    return r

def wanted(f, b, reads):
    """the places in b that the C++ looks up, and the jumps over what is left out: {place: where to}"""
    w, over, o = set(), {}, origin(f)
    if '_MAP' in f:
        inside = lambda v: o <= v < o + len(b)
        for kind, at, why in reads.get(f, []):
            i = at - o
            if kind == 'N': w |= {i, i + 1}
            if kind == 'L':
                if not 0 <= i < len(b) - 1: continue
                if not inside(word(b, i)): w |= {i, i + 1}; i += 2     # how many there are
                while i + 1 < len(b) and inside(word(b, i)): w |= {i, i + 1}; i += 2
        for i in (0x2B, 0x2C):
            if b[i:i + 2] == b'\x1e\xbe' and b[i + 4:i + 6] == b'\x81\xee' and b[i + 0x26] == 0xEB: over[i] = i + 0x28 + b[i + 0x27]
    if 'MONS_' in f: w |= set(range(0, 2 * 32))                 # where the programs of the monsters begin
    if 'SDT' in f: w |= set(range(len(b)))                     # how things are at the start: no program
    if '_PLY' in f: w |= set(range(0, 0x11 + 4 * 64))           # the same of the hero's, and what each level needs
    if re.search(r'BR3MAIN_(DEMO|MAIN|UTY_)', f):               # lists of addresses, and the data
        if f.endswith('.1'): w |= set(range(len(b)))
        near = lambda v: 0x40 <= v < 0xF000
        for s in (0, 1):
            i = s
            while i + 1 < len(b):
                j = i
                while j + 1 < len(b) and near(word(b, j)) and abs(word(b, j) - word(b, i)) < 0x600: j += 2
                if j - i >= 12: w |= set(range(i, j))
                i = max(j, i + 2)
    near = lambda v: 0x40 <= v < 0xF000                        # lists of addresses that a jump or call goes by: as far as they look like some
    for m in re.finditer(rb'\x2e\xff[\x94\x95\x97\xa4\xa5\xa7](?=(..))', b, re.S):
        i = word(m[1], 0) - o
        if not 0 <= i < len(b) - 1: continue
        j = i
        while j + 1 < len(b) and j - i < 200 and near(word(b, j)) and (j == i or b[j + 1] in range(0x40, 0xF0)) and not re.match(rb'[\xe8\xe9\x2e\xc3]', b[j:j + 1]): j += 2
        w |= set(range(i, j))
    for name, first, last in Data:
        if name in f: w |= set(range(first - o, last - o))
    return w, over

def aligned(a, b):
    """for each byte of b its place in a, or -1. Slow, so the answer is kept in CDRECIPE_CACHE if that names a folder."""
    keep = os.environ.get('CDRECIPE_CACHE'); keep = keep and os.path.join(keep, '%08x-%08x.at' % (zlib.crc32(a), zlib.crc32(b)))
    if keep and os.path.exists(keep): return list(struct.unpack('<%di' % len(b), open(keep, 'rb').read()))
    at = [-1] * len(b)
    for t, i, j, k, l in difflib.SequenceMatcher(None, a, b, autojunk=False).get_opcodes():
        if t == 'equal' or t == 'replace' and j - i == l - k:
            for x in range(l - k): at[k + x] = i + x
    if keep:
        with open(keep + '.part', 'wb') as f: f.write(struct.pack('<%di' % len(b), *at))
        os.replace(keep + '.part', keep)
    return at

def recipe(job):
    name, reads = job
    a, b = read(CD, name), read(FD, name)
    if a == b: return None
    at = aligned(a, b)
    own = [not (at[i] >= 0 and a[at[i]] == b[i]) for i in range(len(b))]
    w, over = wanted(name, b, reads)
    what = ['copy' if at[i] >= 0 else 'number' for i in range(len(b))]
    i = 0
    while i < len(b):
        if not own[i]: i += 1; continue
        j = i
        while j < len(b) and own[j]: j += 1
        if j - i >= Short:
            for x in range(i, j): what[x] = 'number' if x in w else 'empty'
        i = j
    for i, to in over.items():
        for x in range(i, to): what[x] = 'empty'
    out, made, i, last = bytearray(), bytearray(), 0, 0
    count = collections.Counter(what)
    while i < len(b):
        j = i
        while j < len(b) and what[j] == what[i] and (what[i] != 'copy' or at[j] - at[i] == j - i) and not (j > i and j in over): j += 1
        n = j - i
        if what[i] == 'copy':
            add = [(x, (b[i + x] - a[at[i] + x]) & 255) for x in range(n) if b[i + x] != a[at[i] + x]]
            out += number(n * 4) + signed(at[i] - last) + number(len(add)); last = at[i] + n; p = 0
            for x, d in add: out += number(x - p) + bytes([d]); p = x
            made += b[i:j]
        elif what[i] == 'number': out += number(n * 4 + 1) + b[i:j]; made += b[i:j]
        elif i in over: out += number(n * 4 + 3) + number(over[i] - i - 2); made += bytes([0xEB, over[i] - i - 2]) + bytes(n - 2)
        else: out += number(n * 4 + 2); made += bytes(n)
        i = j
    longest = 0
    for m in re.finditer('n+', ''.join(x[0] for x in what)): longest = max(longest, len(m[0]))
    return name, a, b, bytes(out), bytes(made), count, longest

if __name__ == '__main__':
    reads = looked_up()
    names = sorted((f for f in set(os.listdir(CD)) & set(os.listdir(FD)) if re.search(r'\.\d+$', f)), key=lambda f: -len(read(FD, f)))
    with get_context('fork').Pool(4) as p: all = [r for r in p.imap_unordered(recipe, [(f, reads) for f in names if read(CD, f) != read(FD, f)], 1) if r]
    one, becomes = {}, {}
    for r in sorted(all, key=lambda r: r[0]):
        k = zlib.crc32(r[1]), len(r[1]); becomes[r[0]] = r[4]
        if one.setdefault(k, r)[4] != r[4]: sys.exit('two results for ' + r[0])
    data = b''
    with open(OUT + '/cdrecipe.inc', 'w') as f:
        print('// Made by tools/cdrecipe.py: where the pieces of the CD version\'s program have to go, and by how much single numbers in them differ,', file=f)
        print('// for the C++ to find what it looks up. What the floppy\'s program has of its own is not in here.', file=f)
        print('constexpr Piece pieces[] = {           // sum and size before, sum and size after, place in the table and its end', file=f)
        for r in sorted(one.values(), key=lambda r: r[0]): print('    {0x%08X, %d, 0x%08X, %d, %d, %d},' % (zlib.crc32(r[1]), len(r[1]), zlib.crc32(r[4]), len(r[4]), len(data), len(data) + len(r[3])), file=f); data += r[3]
        print('};\nconstexpr std::uint8_t table[] = {', file=f)
        for i in range(0, len(data), 40): print(','.join(map(str, data[i:i + 40])) + ',', file=f)
        print('};', file=f)
    pairs = {(fnv(r[4]), fnv(r[2])) for r in one.values() if origin(r[0])}
    places = begins()
    for r in one.values():                                     # routines known by their first 8 bytes, where some of those stay empty
        for at, start in places:
            i = at - origin(r[0])
            if 0 <= i <= len(r[2]) - 8 and fnv(r[2][i:i + 8]) == start: pairs.add((fnv(r[4][i:i + 8]), start))
    for r in one.values():                                     # ranges that repo/system/startup.cpp knows by their sum
        if 'BR3MAIN_' not in r[0]: continue
        first = 2 + word(r[2], 0) + 2                          # BIOS holds the resident part, the first program and the data, each behind its size
        for start, end, total in ranges():
            for base in (0, first):
                if base + end <= len(r[2]) and fnv(r[2][base + start:base + end]) == total: pairs.add((fnv(r[4][base + start:base + end]), total))
    pairs = sorted(pairs)
    if len({x for x, y in pairs}) < len(pairs): sys.exit('one sum for two things')
    with open(OUT + '/cdpairs.inc', 'w') as f:
        print('// Made by tools/cdrecipe.py: sums in the program made from the CD version, and what they are on the floppy disks.', file=f)
        for x, y in pairs:
            if x != y: print('    {0x%08X, 0x%08X},' % (x, y), file=f)
    with open(OUT + '/cdsums.inc', 'w') as f:
        for k in sorted(x for x in os.listdir(CD) if x.endswith('.KHD')):
            h, arc, s = read(CD, k), k[:-4], b''
            for i in range(word(h, 9)):
                e = h[16 + 32 * i:][:12]; s += e; m = e.decode('latin1').replace(' ', '_'); n = 0
                while os.path.exists(f'{CD}/{arc}_{m}.{n}'):
                    f1 = f'{arc}_{m}.{n}'; x = becomes.get(f1, read(CD, f1)); n += 1
                    if len(x) >= 16: s += x
            print('    {"%s", 0x%08X},' % (arc, zlib.crc32(s)), file=f)
    if len(sys.argv) > 5:
        for f, x in becomes.items(): open(os.path.join(sys.argv[5], f), 'wb').write(x)
    c = sum((r[5] for r in one.values()), collections.Counter())
    print(len(one), 'pieces,', len(data), 'bytes in the table;', dict(c), 'longest list of numbers', max(r[6] for r in one.values()))
    for r in sorted(one.values(), key=lambda r: -r[5]['number'])[:16]: print(r[0], dict(r[5]))
