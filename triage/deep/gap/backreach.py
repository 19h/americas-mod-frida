#!/usr/bin/env python3
"""Reverse BFS from target functions over the offline-dump call graph; report which task-graph node roots reach them.

usage: backreach.py NODES_TSV EDGES_TSV MAXDEPTH TARGET[=label] [TARGET...]
Roots of a node = its closure/entry fn (column 5) plus the lea'd fns of a sys thunk (column 7).
Prints, per target, the node indices reached and the shortest path length. The edge set includes
function-pointer references (lea), so a hit means "reachable by call or by address-taken", not proof of a call.
"""
import sys, collections

nodes_tsv, edges_tsv, maxd = sys.argv[1], sys.argv[2], int(sys.argv[3])
targets = sys.argv[4:]
radj = collections.defaultdict(list)
with open(edges_tsv) as f:
    for line in f:
        a, b = line.rstrip("\n").split("\t")
        radj[b].append(a)
roots = collections.defaultdict(list)
for line in list(open(nodes_tsv))[1:]:
    r = line.rstrip("\n").split("\t") + [""] * 8
    for x in [r[4]] + r[6].split(","):
        if x.startswith("sub_"):
            roots[x].append(int(r[0]))
for t in targets:
    name, _, lab = t.partition("=")
    dist = {name: 0}
    q = collections.deque([name])
    hits = {}
    while q:
        a = q.popleft()
        if a in roots:
            for i in roots[a]:
                hits.setdefault(i, (dist[a], a))
        if dist[a] >= maxd:
            continue
        for p in radj.get(a, ()):
            if p not in dist and len(dist) < 200000:
                dist[p] = dist[a] + 1
                q.append(p)
    print("%s (%s): visited %d; nodes %s" % (lab or name, name, len(dist),
          " ".join("%d@%d(%s)" % (i, d, via) for i, (d, via) in sorted(hits.items()))))
