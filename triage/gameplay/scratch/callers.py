#!/usr/bin/env python3
"""List dump functions whose body matches a regex, with hit counts.

usage: callers.py REGEX [REGEX...]
Uses hdr_index.txt (line -> function) next to this script.
"""
import bisect, collections, os, subprocess, sys

D = '/media/null/ares/gta6/ext/early_xmas/game_scarlett_master.exe.c'
here = os.path.dirname(os.path.abspath(__file__))
hl, hn = [], []
for row in open(os.path.join(here, 'hdr_index.txt')):
    a, b = row.split()
    hl.append(int(a))
    hn.append(b)
for pat in sys.argv[1:]:
    out = subprocess.run(['rg', '-n', '--no-filename', pat, D],
                         capture_output=True, text=True).stdout.splitlines()
    c = collections.Counter()
    for l in out:
        n = int(l.split(':', 1)[0])
        i = bisect.bisect_right(hl, n) - 1
        if hl[i] != n:
            c[hn[i]] += 1
    print('##', pat, sum(c.values()), 'hits in', len(c), 'functions')
    for k, v in sorted(c.items()):
        print(k, v)
