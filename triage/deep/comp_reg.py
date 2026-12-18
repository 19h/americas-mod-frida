#!/usr/bin/env python3
"""Extract component registrations (componentTypeId -> manager global, pool global)
for entity types 2/3/4 from the offline dump, then join pool globals to cracked
pool names (hashcrack/cracked.tsv) via the pool-init function that writes them.

usage: comp_reg.py OUT_TSV
"""
import re, sys, csv, bisect

DUMP = '/media/null/ares/gta6/ext/early_xmas/game_scarlett_master.exe.c'
CRACK = '/media/null/ares/gta6/mod/triage/hashcrack/cracked.tsv'
BASE = 0x14ABBF3B0
REC = {0x14ABBF828: 2, 0x14ABBFA60: 3, 0x14ABBFC98: 4}
HDR = re.compile(r'^// --- Function: (\S+) \(0x([0-9A-Fa-f]+)\) ---')
MGR = re.compile(r'\(qword_(14ABBF828|14ABBFA60|14ABBFC98) \+ 8 \* v\d+\) = &(\w+);')
BYT = re.compile(r'^\s*byte_([0-9A-F]+) = v\d+;')
OFF = re.compile(r'ymmword_14ABBF3B0 \+ 568 \* v\d+ \+ (\d+)\)\)')
POOLA = re.compile(r'a3: \*\(_QWORD \*\)(qword_[0-9A-F]+),')
GW = re.compile(r'^\s*(qword_[0-9A-F]+) = ')

regs = []      # (etype, typeId, mgr, pool, regfunc)
pool_writer = {}  # pool global -> set(func addr)
funcs = []     # (addr, name)

cur = None
pending = {}
last_off = None
with open(DUMP, 'r', errors='replace') as f:
    for line in f:
        m = HDR.match(line)
        if m:
            cur = (int(m.group(2), 16), m.group(1))
            funcs.append(cur)
            pending = {}
            last_off = None
            continue
        if cur is None or line.startswith('// @PTN') or line.startswith('// G:'):
            continue
        g = GW.match(line)
        if g:
            pool_writer.setdefault(g.group(1), set()).add(cur[0])
        m = MGR.search(line)
        if m:
            pending['etype'] = REC[int(m.group(1), 16)]
            pending['mgr'] = m.group(2)
            continue
        b = BYT.match(line)
        if b and 'etype' in pending:
            et = pending['etype']
            rec = BASE + 568 * et
            tid = int(b.group(1), 16) - rec - 56
            regs.append([et, tid, pending['mgr'], '', '%X' % cur[0]])
            pending = {}
            continue
        o = OFF.search(line)
        if o:
            last_off = int(o.group(1)) - 56
            continue
        p = POOLA.search(line)
        if p and last_off is not None:
            for r in reversed(regs):
                if r[1] == last_off and r[4] == '%X' % cur[0] and not r[3]:
                    r[3] = p.group(1)
                    break
            last_off = None

funcs.sort()
faddrs = [a for a, _ in funcs]
def func_of(ea):
    i = bisect.bisect_right(faddrs, ea) - 1
    return faddrs[i] if i >= 0 else None

names = {}
for row in csv.DictReader(open(CRACK), delimiter='\t'):
    if row['category'] != 'pool' or row['confidence'] not in ('confirmed', 'plausible'):
        continue
    try:
        fa = func_of(int(row['anchor'], 16))
    except ValueError:
        continue
    names.setdefault(fa, []).append((row['name'], row['hash'], row['confidence']))

out = open(sys.argv[1], 'w')
out.write('etype\ttypeId\tmanager\tpool\tpool_name\thash\tconf\tregfunc\n')
for et, tid, mgr, pool, rf in sorted(regs, key=lambda r: (r[0], r[1])):
    nm = []
    for fa in pool_writer.get(pool, ()):
        nm += names.get(fa, [])
    nm = sorted(set(nm))
    out.write('%d\t%d\t%s\t%s\t%s\t%s\t%s\t%s\n' % (et, tid, mgr, pool,
              '|'.join(n for n, _, _ in nm), '|'.join(h for _, h, _ in nm),
              '|'.join(c for _, _, c in nm), rf))
out.close()
