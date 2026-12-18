#!/usr/bin/env python3
"""For a list of root functions, BFS the offline-dump call graph and report which tagged globals are referenced.

usage: glob_reach.py EDGES_TSV GLOB_REFS_TSV DEPTH ROOTSPEC [ROOTSPEC...]
ROOTSPEC is label=sub_A,sub_B (comma-separated roots). glob_refs.tsv rows: function_ea_hex<TAB>global_name
(from an IDB xref query). Output: label<TAB>reached<TAB>global:min_depth,...
Globals are reported with the minimum call depth at which a referencing function was reached; a reference
through an address-taken function (lea edge) counts too, so treat deep hits as candidates only.
"""
import sys, collections

edges, grefs, depth = sys.argv[1], sys.argv[2], int(sys.argv[3])
adj = collections.defaultdict(list)
for line in open(edges):
    a, b = line.rstrip("\n").split("\t")
    adj[a].append(b)
gmap = collections.defaultdict(set)
for line in open(grefs):
    p = line.rstrip("\n").split("\t")
    if len(p) == 2 and p[0]:
        gmap["sub_%09X" % (int(p[0]) if p[0].isdigit() else int(p[0], 16))].add(p[1])
for spec in sys.argv[4:]:
    label, _, roots = spec.partition("=")
    roots = [r for r in roots.split(",") if r]
    dist = {r: 0 for r in roots}
    q = collections.deque(roots)
    found = {}
    while q:
        a = q.popleft()
        for g in gmap.get(a, ()):
            found.setdefault(g, dist[a])
        if dist[a] >= depth:
            continue
        for b in adj.get(a, ()):
            if b not in dist and len(dist) < 5000:
                dist[b] = dist[a] + 1
                q.append(b)
    print("%s\t%d\t%s" % (label, len(dist), ",".join("%s:%d" % kv for kv in sorted(found.items(), key=lambda kv: kv[1]))))
