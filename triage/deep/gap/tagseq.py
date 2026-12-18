#!/usr/bin/env python3
"""Tag an ordered call sequence (exported from IDA: 'S<n>' = stage marker, 'Q<x>' = sub_1452D22E0 arg,
otherwise a hex function address) with techniques/strings reachable within DEPTH levels in the offline call graph.

usage: tagseq.py SEQ_FILE CG_TSV GV_TSV STRS_TSV NAMES_TSV DEPTH
"""
import re, sys, collections

seq_p, cg_p, gv_p, st_p, nm_p, depth = sys.argv[1:7]; depth = int(depth)
cg = collections.defaultdict(list)
for l in open(cg_p):
    a, b = l.rstrip("\n").split("\t"); cg[a].append(b)
gv = collections.defaultdict(set)
for l in open(gv_p):
    a, b = l.rstrip("\n").split("\t"); gv[a].add(b)
strs = collections.defaultdict(set)
for l in open(st_p):
    a, b = l.rstrip("\n").split("\t", 1)
    if len(b) < 60: strs[a].add(b)
tech = collections.defaultdict(set)
for l in open(nm_p):
    p = l.rstrip("\n").split("\t")
    if p[0] != "sub_141ADCC20" or not p[2]: continue
    m = re.search(r"((?:qword|ymmword|xmmword)_[0-9A-F]{9})", p[3])
    if m: tech[m.group(1)].add(p[2])
def tags(f):
    seen = {f: 0}; q = collections.deque([f])
    while q:
        x = q.popleft()
        if seen[x] >= depth: continue
        for c in cg.get(x, ()):
            if c not in seen and len(seen) < 2000:
                seen[c] = seen[x] + 1; q.append(c)
    t = set(); s = set()
    for x in seen:
        for g in gv.get(x, ()): t |= tech.get(g, set())
        s |= strs.get(x, set())
    return t, s
done = set()
for tok in open(seq_p).read().split():
    if tok[0] in "SQ":
        print(("== stage " if tok[0] == "S" else "   [sub_1452D22E0 ") + tok[1:] + ("" if tok[0] == "S" else "]")); continue
    f = "sub_" + tok if re.fullmatch(r"[0-9A-F]{9}", tok) else tok
    if f in done: continue
    done.add(f)
    t, s = tags(f)
    if t or s:
        print(f"   {f}: tech=[{', '.join(sorted(t))[:200]}] strs=[{' | '.join(sorted(s))[:160]}]")
