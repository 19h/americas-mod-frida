#!/usr/bin/env python3
"""joaat hash cracker: crack.py <hashes...>  (reads candidates from _strings.txt + words.txt)"""
import re, sys, os

def joaat(s):
    h = 0
    for c in s.lower().encode('latin1', 'ignore'):
        h = (h + c) & 0xffffffff
        h = (h + (h << 10)) & 0xffffffff
        h ^= h >> 6
    h = (h + (h << 3)) & 0xffffffff
    h ^= h >> 11
    h = (h + (h << 15)) & 0xffffffff
    return h

here = os.path.dirname(os.path.abspath(__file__))
T = {int(x, 16) & 0xffffffff for x in sys.argv[1:]}
cands = set()
for fn in ('_strings.txt', 'words.txt'):
    p = os.path.join(here, fn)
    if not os.path.exists(p):
        continue
    for line in open(p, encoding='latin1'):
        s = line.strip()
        if len(s) < 120:
            cands.add(s)
        for w in re.findall(r'[A-Za-z_][A-Za-z0-9_]{2,60}', s):
            cands.add(w)
found = {}
for c in cands:
    for v in (c, 'C' + c, 'fw' + c, c + 's', 'C' + c + 's', c + ' Pool', c.replace('_', ' ')):
        h = joaat(v)
        if h in T:
            found.setdefault(h, set()).add(v)
for t in sys.argv[1:]:
    print(t, sorted(found.get(int(t, 16) & 0xffffffff, []))[:6])
