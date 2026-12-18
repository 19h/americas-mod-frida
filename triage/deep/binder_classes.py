#!/usr/bin/env python3
"""For every function in the dump that registers natives, list 64-bit class keys it resolves.
Usage: binder_classes.py <dump.c> <natives.tsv> <out.tsv>
Looks for calls to sub_141C03370 / scrThread_FindClassByHash64 / sub_14143D9F0 with a literal 64-bit key,
plus the module/dispatch-base object passed to sub_1453D3CE0 / scrModule_GetTypeMethodBase.
"""
import re, sys
from collections import defaultdict

dump, nat, out = sys.argv[1:4]
regs = defaultdict(lambda: [0, 0, []])  # registrar -> [rows, named, names]
for ln in open(nat):
    p = ln.rstrip('\n').split('\t')
    if p[0] == 'registrar':
        continue
    r = regs[p[0].lower()]
    r[0] += 1
    if p[3]:
        r[1] += 1
        r[2].append(p[3])

fn_re = re.compile(r'^// --- Function: (\w+) \(0x([0-9A-Fa-f]+)\)')
key_re = re.compile(r'(?:sub_141C03370|scrThread_FindClassByHash64|sub_14143D9F0)\([^;]*?(?:a2: )?(0x[0-9A-Fa-f]{9,16}|-?\d{10,20})(?:LL|uLL|u)?')
base_re = re.compile(r'(?:sub_1453D3CE0|scrModule_GetTypeMethodBase|scrClass_GetDispatchBase)\([^;]*?&?(\w+)')
cur = None
info = {}
for ln in open(dump, errors='replace'):
    m = fn_re.match(ln)
    if m:
        a = '0x' + m.group(2).lower().lstrip('0')
        cur = a if a in regs else None
        if cur:
            info[cur] = [set(), set()]
        continue
    if cur is None:
        continue
    if ln.startswith('// --- End Function'):
        cur = None
        continue
    for k in key_re.findall(ln):
        v = int(k, 0) & 0xFFFFFFFFFFFFFFFF
        info[cur][0].add('%016X' % v)
    for b in base_re.findall(ln):
        info[cur][1].add(b)

with open(out, 'w') as o:
    o.write('registrar\trows\tnamed\tclass_keys\tmodule\tsample_names\n')
    for r, (n, nn, names) in sorted(regs.items(), key=lambda x: -x[1][0]):
        k, b = info.get(r, (set(), set()))
        o.write('%s\t%d\t%d\t%s\t%s\t%s\n' % (r, n, nn, ','.join(sorted(k)), ','.join(sorted(b)),
                                              ','.join(sorted(set(names))[:25])))
print('registrars', len(regs), 'with keys', sum(1 for r in info if info[r][0]))
