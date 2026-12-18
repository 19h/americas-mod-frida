#!/usr/bin/env python3
"""Per world-task-graph node: BFS over the offline-dump call graph and report labelled functions reached.

usage: reach.py NODES_TSV EDGES_TSV IDB_NAMED_TSV TREE_MD OUT_TSV [DEPTH]
Labels come from IDB user names (idb_named.tsv) and skeleton entries in tree.md ("Name (0xHASH) `sub_X`").
Pool globals are noted when a reached function references g_*Pool in the IDB (not available offline); the
edges file only contains sub_/loc_ tokens, so labels are attached by address.
"""
import sys, re, collections

nodes_tsv, edges_tsv, named_tsv, tree_md, out_tsv = sys.argv[1:6]
depth = int(sys.argv[6]) if len(sys.argv) > 6 else 4
adj = collections.defaultdict(list)
with open(edges_tsv) as f:
    for line in f:
        a, b = line.rstrip("\n").split("\t")
        if b.startswith("sub_") or b.startswith("loc_"):
            adj[a].append(b)
label = {}
with open(named_tsv) as f:
    for line in f:
        ea, name = line.rstrip("\n").split("\t")
        label["sub_%09X" % int(ea, 16)] = name
skel = re.compile(r"- (?:group )?([A-Za-z_][\w]*) \((0x[0-9A-F]{8})\) `(sub_[0-9A-F]{9})`")
with open(tree_md) as f:
    for line in f:
        m = skel.search(line)
        if m and m.group(3) not in label:
            label[m.group(3)] = "skel:" + m.group(1)
CAM = "sub_140C6C630"
rows = [l.rstrip("\n").split("\t") for l in open(nodes_tsv)][1:]
with open(out_tsv, "w") as o:
    o.write("i\tcam\treached\tlabels\n")
    for r in rows:
        r += [""] * (8 - len(r))
        roots = [x for x in [r[4]] + r[6].split(",") if x.startswith("sub_")]
        seen = set(roots); frontier = list(roots); labs = []; cam = ""
        for d in range(depth + 1):
            nf = []
            for a in frontier:
                if a == CAM:
                    cam = "CAM@%d" % d
                if a in label and label[a] not in labs:
                    labs.append("%s@%d" % (label[a], d))
                for b in adj.get(a, ()):
                    if b not in seen and len(seen) < 4000:
                        seen.add(b); nf.append(b)
            frontier = nf
        o.write("%s\t%s\t%d\t%s\n" % (r[0], cam, len(seen), ",".join(labs[:14])))
print("ok")
