#!/usr/bin/env python3
# usage: scan.py REGEX [REGEX...]  -> print functions in the offline dump whose body matches all regexes
import re, sys
D = '/media/null/ares/gta6/ext/early_xmas/game_scarlett_master.exe.c'
hdr = re.compile(r'^// --- Function: (\S+) \(0x([0-9A-Fa-f]+)\)')
pats = [re.compile(p) for p in sys.argv[1:]]
cur = None
buf = []


def check(name, buf):
    txt = ''.join(buf)
    if all(p.search(txt) for p in pats):
        print(name, len(txt))


with open(D, errors='replace') as f:
    for line in f:
        if line.startswith('// --- Function:'):
            if cur:
                check(cur, buf)
            m = hdr.match(line)
            cur = m.group(2) if m else None
            buf = []
        elif cur is not None and not line.startswith('//'):
            buf.append(line)
    if cur:
        check(cur, buf)
