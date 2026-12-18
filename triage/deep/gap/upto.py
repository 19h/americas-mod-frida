#!/usr/bin/env python3
"""Reverse call-graph search: from functions that use a technique (or a given function), find which
draw-list node functions / render-stage setters reach them.

usage: upto.py CG_TSV GV_TSV NAMES_TSV DEPTH TARGET [TARGET...]
TARGET is either a technique name registered via sub_141ADCC20 (e.g. postfx_aces) or a function (sub_XXXXXXXXX).
Anchors: DL node functions (and their +0x10 bodies) and render-stage setters (functions calling sub_140369A50).
Prints for each target: consumer functions and the anchors reached with the shortest path.
"""
import re, sys, collections

cg_p, gv_p, nm_p, depth = sys.argv[1:5]; depth = int(depth); targets = sys.argv[5:]
rev = collections.defaultdict(set); fwd = collections.defaultdict(set)
for l in open(cg_p):
    a, b = l.rstrip("\n").split("\t"); rev[b].add(a); fwd[a].add(b)
users = collections.defaultdict(set)
for l in open(gv_p):
    a, b = l.rstrip("\n").split("\t"); users[b].add(a)
tg = collections.defaultdict(set); initf = collections.defaultdict(set)
for l in open(nm_p):
    p = l.rstrip("\n").split("\t")
    if p[0] != "sub_141ADCC20": continue
    m = re.search(r"((?:qword|ymmword|xmmword)_[0-9A-F]{9})", p[3])
    if m: tg[p[2]].add(m.group(1)); initf[p[2]].add(p[1])
DL = {"sub_1415B4AA0":1,"sub_140DB6500":6,"sub_1408D8210":7,"sub_140986AE0":8,"sub_1432B9E50":10,"sub_141258AD0":11,
 "sub_1411544B0":13,"sub_141304DD0":14,"sub_1404ADB60":15,"sub_1408E8EB0":16,"sub_140A8DD00":17,"sub_140652950":19,
 "sub_1412E2BB0":19,"sub_140657280":21,"sub_14111C540":23,"sub_1406B6700":27,"sub_140D299F0":28,"sub_140FDAAD0":30,
 "sub_142009790":32,"sub_1409AD240":33,"sub_140D3AC60":36,"sub_1404413B0":36,"sub_14093CD10":37,"sub_140557A90":40,
 "sub_143299F90":41,"sub_14122D9C0":42,"sub_14329C020":43,"sub_140280000":44,"sub_140F23EA0":45,"sub_14048D680":46,
 "sub_14048D6B0":47,"sub_14132B9A0":48,"sub_140C02530":58,"sub_14329D910":60,"sub_142246990":62,"sub_142246A40":64,
 "sub_141353D40":65,"sub_140CEF7E0":66,"sub_143297500":66,"sub_140FD2D80":67,"sub_140FC5720":67,"sub_140C4B6C0":67,
 "sub_1407E8BF0":67,"sub_143297510":67,"sub_143297570":67,"sub_14047DF60":83,"sub_140527B80":90}
stage = {a for a in rev["sub_140369A50"]}
for t in targets:
    if t.startswith("sub_"):
        cons = {t}
    else:
        cons = set()
        for g in tg.get(t, ()):
            cons |= users[g]
        cons -= initf.get(t, set())
    print(f"## {t}: consumers={len(cons)} {' '.join(sorted(cons))[:400]}")
    prev = {c: None for c in cons}; q = collections.deque((c, 0) for c in cons); hits = []
    while q:
        f, d = q.popleft()
        if (f in DL or f in stage) and f not in cons or (f in DL):
            path = [f]; x = f
            while prev[x] is not None:
                x = prev[x]; path.append(x)
            hits.append((d, f, path))
            if f in DL: continue
        if d >= depth: continue
        for c in rev.get(f, ()):
            if c not in prev:
                prev[c] = f; q.append((c, d + 1))
    seen = set()
    for d, f, path in sorted(hits)[:14]:
        tag = f"DL{DL[f]}" if f in DL else "stage-setter"
        print(f"   d={d} {tag} {f}: {' <- '.join(reversed(path))}"[:330])
