#!/usr/bin/env python3
"""Closes the 1:10m coastlines (the C lines of data/map/detail.txt) into rings, so that the map fills the land with the
very same outline it draws.  tools/land_rings.py data/map/detail.txt   (rewrites it; running it twice changes nothing)

Natural Earth cuts the coast of Eurasia, America and Antarctica in pieces, and cuts everything at the 180° meridian.
The pieces are joined by their ends; along 180° (and around the South Pole) a seam is added, which mapview.c fills but
does not draw."""
import sys
from collections import defaultdict
path = sys.argv[1]
rest, lines = [], []
for l in open(path, encoding='utf-8'):
    if not l.startswith('C '): rest.append(l); continue
    v = list(map(int, l[2:].split())); x = y = 0; p = []
    for i in range(0, len(v) - 1, 2): x += v[i]; y += v[i + 1]; p.append((x, y))
    lines.append(p)
closed = [p for p in lines if p[0] == p[-1]]
pieces = [p for p in lines if p[0] != p[-1]]
ends = defaultdict(int)
for p in pieces: ends[p[0]] += 1; ends[p[-1]] += 1
loose = sorted(k for k, n in ends.items() if n % 2)
for side in (-180000, 180000):
    e = [k for k in loose if k[0] == side and k[1] > -80000]
    assert len(e) % 2 == 0, e
    pieces += [[e[i], e[i + 1]] for i in range(0, len(e), 2)]
south = [k for k in loose if k[1] <= -80000]
if south:
    a, b = sorted(south)
    pieces.append([a, (-180000, -90000), (180000, -90000), b])
assert all(abs(k[0]) == 180000 for k in loose), loose
while pieces:
    r = pieces.pop()
    while r[0] != r[-1]:
        for i, p in enumerate(pieces):
            if p[0] == r[-1]: r += p[1:]; break
            if p[-1] == r[-1]: r += p[-2::-1]; break
        else: raise SystemExit(f'a coast that does not close at {r[-1]}')
        del pieces[i]
    closed.append(r)
with open(path, 'w', encoding='utf-8') as f:
    f.write(rest[0])
    for p in closed:
        x = y = 0; out = []
        for a, b in p: out += [a - x, b - y]; x, y = a, b
        f.write('C ' + ' '.join(map(str, out)) + '\n')
    f.writelines(rest[1:])
print(len(closed), 'rings,', sum(map(len, closed)), 'points; the longest,', max(map(len, closed)))
