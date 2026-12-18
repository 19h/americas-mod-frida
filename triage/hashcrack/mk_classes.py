#!/usr/bin/env python3
"""mk_classes.py <out.txt> <cracked.tsv> <ident.txt> <extra lists...>
Class-like names: cracked skel/pool/classid names (without ::method),
identifiers matching ^(C|fw|cam|aud|grc|ph|rage)[A-Z]\\w+ and extra lists."""
import sys, re
out = set()
pat = re.compile(r'^(C|fw|cam|aud|grc|ph|rage|ai|net|snet|str|sys|ui|fwui)[A-Z][A-Za-z0-9]+$')
for l in open(sys.argv[2]):
    p = l.rstrip('\n').split('\t')
    if p[0] == 'hash':
        continue
    if p[2].startswith('skel') or p[2] in ('pool', 'classid') or (p[5] != 'weak' and p[2] in ('reflect',)):
        for n in p[1].split('|'):
            out.add(n.split('::')[0])
for l in open(sys.argv[3], errors='replace'):
    s = l.strip()
    if pat.match(s) and len(s) <= 48:
        out.add(s)
for f in sys.argv[4:]:
    for l in open(f, errors='replace'):
        s = l.strip().split('::')[0]
        if s and re.match(r'^[A-Za-z_]\w*$', s):
            out.add(s)
with open(sys.argv[1], 'w') as f:
    f.write(''.join(s + '\n' for s in sorted(out)))
print(len(out))
