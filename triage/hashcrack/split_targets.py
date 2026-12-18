#!/usr/bin/env python3
"""split_targets.py <targets.tsv> <outdir> : write per-category hash lists
(<cat>.txt), plus all.txt, skel.txt (all skel_*) and small.txt
(skel + pool + thread + classid categories: the high-value low-count set)."""
import sys, os, collections
src, out = sys.argv[1], sys.argv[2]
os.makedirs(out, exist_ok=True)
cats = collections.defaultdict(set)
for line in open(src):
    if line.startswith('hash\t'):
        continue
    h, c = line.split('\t')[:2]
    cats[c].add(h)
    cats['all'].add(h)
    if c.startswith('skel'):
        cats['skel'].add(h)
    if c.startswith('skel') or c in ('pool', 'thread', 'classid'):
        cats['small'].add(h)
for c, hs in cats.items():
    with open(os.path.join(out, c + '.txt'), 'w') as f:
        f.write(''.join(h + '\n' for h in sorted(hs)))
    print(c, len(hs))
