#!/usr/bin/env python3
"""Map draw-list node functions to render passes using the offline call graph.

usage: dlmap.py CG_TSV GV_TSV STRS_TSV DEPTH
Reads the DL type -> node fn table and the seed (pass-init) functions below; for each seed collects the
globals it references that few other functions touch (<= 40 referrers), finds the per-frame consumers of those
globals, then BFS from each DL node fn (depth DEPTH) and reports which seed families and which string
literals are reachable. Output is printed to stdout.
"""
import sys, collections

cg_p, gv_p, st_p, depth = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4])
DL = {
 1:["sub_1415B4AA0"],6:["sub_140DB6500"],7:["sub_1408D8210"],8:["sub_140986AE0"],10:["sub_1432B9E50"],
 11:["sub_141258AD0"],13:["sub_1411544B0"],14:["sub_141304DD0"],15:["sub_1404ADB60"],16:["sub_1408E8EB0"],
 17:["sub_140A8DD00"],19:["sub_140652950","sub_1412E2BB0"],21:["sub_140657280"],23:["sub_14111C540"],
 27:["sub_1406B6700"],28:["sub_140D299F0"],30:["sub_140FDAAD0"],32:["sub_142009790"],33:["sub_1409AD240"],
 36:["sub_140D3AC60","sub_1404413B0"],37:["sub_14093CD10"],40:["sub_140557A90"],41:["sub_143299F90"],
 42:["sub_14122D9C0"],43:["sub_14329C020"],44:["sub_140280000"],45:["sub_140F23EA0"],46:["sub_14048D680"],
 47:["sub_14048D6B0"],48:["sub_14132B9A0"],58:["sub_140C02530"],60:["sub_14329D910"],62:["sub_142246990"],
 64:["sub_142246A40"],65:["sub_141353D40"],66:["sub_140CEF7E0","sub_143297500"],
 67:["sub_140FD2D80","sub_140FC5720","sub_140C4B6C0","sub_1407E8BF0","sub_143297510","sub_143297570"],
 83:["sub_14047DF60"],90:["sub_140527B80"],
}
SEEDS = {"lighting":"sub_140CBD110","gbuffer":"sub_145A2BFD0","shadowmask_clear":"sub_1416C8260",
         "shadow_reveal":"sub_141116B90","lut":"sub_141F8DCE0","aces":"sub_145B06AA0","bloom":"sub_141DF8210",
         "fidelityfx":"sub_1428EF700"}
cg = collections.defaultdict(set)
for l in open(cg_p):
    a, b = l.rstrip("\n").split("\t"); cg[a].add(b)
g_of = collections.defaultdict(set); f_of = collections.defaultdict(set)
for l in open(gv_p):
    a, b = l.rstrip("\n").split("\t"); g_of[a].add(b); f_of[b].add(a)
strs = collections.defaultdict(set)
for l in open(st_p):
    a, b = l.rstrip("\n").split("\t", 1); strs[a].add(b)
fam = collections.defaultdict(set)   # function -> seed families it consumes
for name, s in SEEDS.items():
    fam[s].add(name)
    for g in g_of.get(s, ()):
        users = f_of[g]
        if len(users) <= 40:
            for u in users:
                fam[u].add(name)
for t in sorted(DL):
    seen = {}; q = collections.deque()
    for r in DL[t]:
        seen[r] = 0; q.append(r)
    while q:
        f = q.popleft()
        if seen[f] >= depth: continue
        for c in cg.get(f, ()):
            if c not in seen and len(seen) < 6000:
                seen[c] = seen[f] + 1; q.append(c)
    hits = collections.Counter(); hitd = {}
    for f, d in seen.items():
        for n in fam.get(f, ()):
            hits[n] += 1; hitd[n] = min(hitd.get(n, 99), d)
    ss = set()
    for f, d in seen.items():
        if d <= min(depth, 3):
            ss |= {s for s in strs.get(f, ()) if len(s) < 60}
    print(f"DL{t:3d} nodes={len(seen):5d} seeds=" + ",".join(f"{n}@{hitd[n]}x{hits[n]}" for n in sorted(hits)))
    if ss:
        print("        strs:", " | ".join(sorted(ss))[:700])
