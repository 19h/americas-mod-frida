#!/usr/bin/env python3
"""Scan the offline dump for per-entity-type component accessors.

Pattern (D-entries): v = 568 * ((h >> 17) & 0x1F); slot = *(u8*)(&ymmword_14ABBF3B0 + v + OFF);
Writes a TSV: func_addr, OFF, line_count_of_func, uses_+0x20_map, first callers count (n/a).
usage: comp_scan.py OUT_TSV
"""
import re, sys

DUMP = '/media/null/ares/gta6/ext/early_xmas/game_scarlett_master.exe.c'
HDR = re.compile(r'^// --- Function: (\S+) \(0x([0-9A-Fa-f]+)\) ---')
OFFRE = re.compile(r'unsigned __int8 \*\)&ymmword_14ABBF3B0 \+ v\d+ \+ (\d+)\)')
OFFRE2 = re.compile(r'\(\(unsigned __int8 \*\)&ymmword_14ABBF3B0 \+ v\d+ \+ (\d+)\)')
TABLE = '568LL *'

out = open(sys.argv[1], 'w')
cur = None; addr = None; body = []
def flush():
    if cur is None:
        return
    txt = '\n'.join(body)
    if 'ymmword_14ABBF3B0' in txt and TABLE in txt:
        offs = sorted(set(int(x) for x in OFFRE.findall(txt)))
        out.write('%s\t%s\t%d\t%s\n' % (addr, cur, len(body), ','.join(map(str, offs))))
with open(DUMP, 'r', errors='replace') as f:
    for line in f:
        m = HDR.match(line)
        if m:
            flush()
            cur, addr = m.group(1), m.group(2)
            body = []
            continue
        if cur is not None:
            body.append(line.rstrip('\n'))
            if len(body) > 4000:
                body = body[-4000:]
flush()
out.close()
