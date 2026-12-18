#!/usr/bin/env python3
"""Extract type-specific component map registrations (slot -> manager, pool)
for the ped (0x145AE6A70 -> map 0x14ABBEEB8), vehicle (0x145AE57E0 -> 0x14ABBDFD0)
and object (0x145ADF1D0 -> 0x14ABBE010) maps from the offline dump, and join pool
globals to cracked pool names.

usage: comp_reg2.py OUT_TSV
"""
import re, sys, csv, bisect, subprocess

DUMPFN = '/media/null/ares/gta6/mod/triage/deep/dumpfn.py'
DUMP = '/media/null/ares/gta6/ext/early_xmas/game_scarlett_master.exe.c'
CRACK = '/media/null/ares/gta6/mod/triage/hashcrack/cracked.tsv'
FUNCS = {'145AE6A70': 'ped', '145AE57E0': 'vehicle', '145ADF1D0': 'object'}
SLOT0 = re.compile(r'\+ 8 \* v2\) = &(\w+);')
SLOTK = re.compile(r'\+ 8LL \* \(unsigned int\)\(\*a2 \+ (\d+)\)\) = &(\w+);')
POOL = re.compile(r'a3: \*\(_QWORD \*\)(qword_[0-9A-F]+),')
HDR = re.compile(r'^// --- Function: (\S+) \(0x([0-9A-Fa-f]+)\) ---')
GW = re.compile(r'^\s*(qword_[0-9A-F]+) = ')

rows = []
for fa, kind in FUNCS.items():
    txt = subprocess.run(['python3', DUMPFN, '--code-only', '--max', '100000', fa],
                         capture_output=True, text=True).stdout
    cur = None
    for line in txt.splitlines():
        m = SLOT0.search(line)
        if m:
            cur = [kind, 0, m.group(1), '']
            rows.append(cur); continue
        m = SLOTK.search(line)
        if m:
            cur = [kind, int(m.group(1)), m.group(2), '']
            rows.append(cur); continue
        p = POOL.search(line)
        if p and cur is not None and not cur[3]:
            cur[3] = p.group(1)

# pool global -> writer function
pool_writer = {}
funcs = []
cur = None
with open(DUMP, 'r', errors='replace') as f:
    for line in f:
        m = HDR.match(line)
        if m:
            cur = int(m.group(2), 16); funcs.append(cur); continue
        g = GW.match(line)
        if g and cur is not None:
            pool_writer.setdefault(g.group(1), set()).add(cur)
funcs.sort()
def func_of(ea):
    i = bisect.bisect_right(funcs, ea) - 1
    return funcs[i] if i >= 0 else None
names = {}
for row in csv.DictReader(open(CRACK), delimiter='\t'):
    if row['category'] != 'pool':
        continue
    try:
        fa = func_of(int(row['anchor'], 16))
    except ValueError:
        continue
    names.setdefault(fa, []).append((row['name'], row['hash'], row['confidence']))

out = open(sys.argv[1], 'w')
out.write('map\tslot\tmanager\tpool\tpool_name\thash\tconf\tpool_init\n')
for kind, slot, mgr, pool in rows:
    nm = []; wr = sorted(pool_writer.get(pool, ()))
    for w in wr:
        nm += names.get(w, [])
    nm = sorted(set(nm))
    out.write('%s\t%d\t%s\t%s\t%s\t%s\t%s\t%s\n' % (kind, slot, mgr, pool,
              '|'.join(n for n, _, _ in nm), '|'.join(h for _, h, _ in nm),
              '|'.join(c for _, _, c in nm), ','.join('%X' % w for w in wr)))
out.close()
