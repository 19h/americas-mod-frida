#!/usr/bin/env python3
"""Tally field offsets read/written through the result of an accessor in the offline dump.

usage: tally.py ACCESSOR [window] [--show OFF]
Finds `vN = ACCESSOR(` (or `ACCESSOR(...)` assigned) and, within `window` following lines,
counts `*(T *)(vN + OFF)` patterns; reports offset, type, read/write counts.
Reads only the offline dump; prints to stdout.
"""
import re, sys, collections
DUMP = '/media/null/ares/gta6/ext/early_xmas/game_scarlett_master.exe.c'
acc = sys.argv[1]
win = int(sys.argv[2]) if len(sys.argv) > 2 and sys.argv[2].isdigit() else 8
show = None
if '--show' in sys.argv:
    show = int(sys.argv[sys.argv.index('--show') + 1])
assign = re.compile(r'\b(v\d+|a\d+)\s*=\s*(?:\([^)]*\))?\s*' + re.escape(acc) + r'\(')
cnt = collections.Counter()
ex = {}
buf = collections.deque(maxlen=0)
pending = []
with open(DUMP, errors='replace') as f:
    for ln, line in enumerate(f, 1):
        newp = []
        for var, left, fn in pending:
            pat = re.compile(r'\*\(\(?([A-Za-z_0-9 ]+\*?)\s*\*\)\(' + var + r' \+ (\d+)\)\)?(\s*[-+*/|&^]?=(?!=))?')
            for m in pat.finditer(line):
                off = int(m.group(2)); w = bool(m.group(3))
                key = (off, m.group(1).strip(), 'W' if w else 'R')
                cnt[key] += 1
                if show == off:
                    print(f'{ln}: {line.strip()[:200]}')
            pat2 = re.compile(r'\*\(\(?([A-Za-z_0-9 ]+\*?)\s*\*\)' + var + r'\)?(\s*[-+*/|&^]?=(?!=))?')
            for m in pat2.finditer(line):
                key = (0, m.group(1).strip(), 'W' if m.group(2) else 'R')
                cnt[key] += 1
            if left > 1 and not re.search(r'\b' + var + r'\s*=(?!=)', line):
                newp.append((var, left - 1, fn))
        pending = newp
        m = assign.search(line)
        if m:
            pending.append((m.group(1), win, ln))
for (off, t, rw), n in sorted(cnt.items()):
    print(f'+0x{off:X}\t{off}\t{t}\t{rw}\t{n}')
