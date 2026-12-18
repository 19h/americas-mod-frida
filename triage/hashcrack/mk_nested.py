#!/usr/bin/env python3
"""mk_nested.py <cracked.tsv> <metanames.tsv> <out_base.txt> <out_suffix.txt>
base   : case-preserved names of non-weak reflect hits + MetaNames heads (text before first '__')
suffix : '__'-joined tails seen in MetaNames (e.g. '__Tunables', '__Tunables__Rendering')
Both written in original case (for case-preserving jcrack -c)."""
import sys
cr, mn, ob, os_ = sys.argv[1:5]
base, suf = set(), set()
for l in open(cr):
    p = l.rstrip('\n').split('\t')
    if p[0] != 'hash' and p[2] == 'reflect' and p[5] != 'weak':
        for n in p[1].split('|'):
            base.add(n.split('__')[0])
for l in open(mn):
    h, n = l.rstrip('\n').split('\t')
    if '__' in n:
        parts = n.split('__')
        base.add(parts[0])
        for i in range(1, len(parts)):
            suf.add('__' + '__'.join(parts[i:]))
            suf.add('__' + parts[i])
with open(ob, 'w') as f:
    f.write(''.join(s + '\n' for s in sorted(base) if s))
with open(os_, 'w') as f:
    f.write(''.join(s + '\n' for s in sorted(suf)))
print(len(base), len(suf))
