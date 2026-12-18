#!/usr/bin/env python3
"""Per-target context dictionaries from the CodeDumper pseudocode dump.

usage: ctxwords.py <dump.c> <exe> <scan_prefix> <targets.tsv> <remdir> <outdir> <cats,comma> [depth]

For each remaining target of the given categories, pick a context root:
  skel_*  : the function registered at the call site (slot-1 lea)
  others  : the function containing the anchor call site
Walk callees to <depth> (default 2, at most 80 functions) and collect string
literals; split them into CamelCase/snake parts.  Writes
  <outdir>/<hash>.words  (one part per line)
  <outdir>/<hash>.tgt    (the single target)
  <outdir>/index.tsv     hash  cat  root  nfuncs  nwords
"""
import sys, re, os, bisect, struct, collections
import pefile

DUMP, EXE, PFX, TG, REM, OUT, CATS = sys.argv[1:8]
DEPTH = int(sys.argv[8]) if len(sys.argv) > 8 else 2
CATS = CATS.split(',')
os.makedirs(OUT, exist_ok=True)

func_re = re.compile(r'^// --- Function: (\S+) \((0x[0-9A-Fa-f]+)\) ---')
str_re = re.compile(r'"((?:[^"\\]|\\.){2,200})"')
call_re = re.compile(r'\bsub_([0-9A-F]{6,})\b')
CAMEL = re.compile(r'[A-Z]+(?=[A-Z][a-z])|[A-Z]?[a-z]+|[A-Z]+|[0-9]+')

strs = collections.defaultdict(set)
callees = collections.defaultdict(set)
cur = None
with open(DUMP, 'r', errors='replace') as f:
    for line in f:
        if line.startswith('// --- Function:'):
            m = func_re.match(line)
            cur = int(m.group(2), 16) if m else None
            continue
        if cur is None:
            continue
        if '"' in line:
            for m in str_re.finditer(line):
                strs[cur].add(m.group(1))
        if 'sub_' in line:
            for m in call_re.finditer(line):
                callees[cur].add(int(m.group(1), 16))
print('functions parsed', len(callees), file=sys.stderr)

pe = pefile.PE(EXE, fast_load=True)
base = pe.OPTIONAL_HEADER.ImageBase
pd = [s for s in pe.sections if s.Name.rstrip(b'\0') == b'.pdata'][0].get_data()
starts = sorted({base + struct.unpack_from('<I', pd, i)[0] for i in range(0, len(pd) - 11, 12)} - {base})


def containing(ea):
    i = bisect.bisect_right(starts, ea) - 1
    return starts[i] if i >= 0 else None


slot1 = {}
for line in open(PFX + '.calls.tsv'):
    site, callee, slot, kind, val = line.rstrip('\n').split('\t')
    if slot == '1' and kind == 'lea':
        slot1[int(site, 16)] = int(val, 16)

rem = set()
for c in CATS:
    p = os.path.join(REM, c + '.txt')
    if os.path.exists(p):
        rem |= {(l.strip(), c) for l in open(p) if l.strip()}

roots = collections.defaultdict(set)
for line in open(TG):
    p = line.rstrip('\n').split('\t')
    if p[0] == 'hash' or (p[0], p[1]) not in rem:
        continue
    site = int(p[2], 16)
    if p[1].startswith('skel') and site in slot1:
        roots[(p[0], p[1])].add(slot1[site])
    else:
        r = containing(site)
        if r:
            roots[(p[0], p[1])].add(r)

idx = open(os.path.join(OUT, 'index.tsv'), 'w')
for (h, c), rs in roots.items():
    seen, frontier = set(rs), list(rs)
    for d in range(DEPTH):
        nxt = []
        for fn in frontier:
            for cal in callees.get(fn, ()):
                if cal not in seen and len(seen) < 80:
                    seen.add(cal)
                    nxt.append(cal)
        frontier = nxt
    words = set()
    for fn in seen:
        for s in strs.get(fn, ()):
            for chunk in re.split(r'[^A-Za-z0-9]+', s):
                if not chunk:
                    continue
                words.add(chunk)
                for p in CAMEL.findall(chunk):
                    if len(p) >= 2:
                        words.add(p)
    with open(os.path.join(OUT, h + '.words'), 'w') as f:
        f.write(''.join(w + '\n' for w in sorted(words)))
    with open(os.path.join(OUT, h + '.tgt'), 'w') as f:
        f.write(h + '\n')
    idx.write(f'{h}\t{c}\t{",".join("%x" % r for r in sorted(rs))}\t{len(seen)}\t{len(words)}\n')
idx.close()
print('targets with context', len(roots), file=sys.stderr)
