#!/usr/bin/env python3
"""quoted.py <out.txt> <src>... : write every "double-quoted" identifier-like
literal found in the sources, one per line."""
import sys, re
out = set()
for p in sys.argv[2:]:
    for m in re.finditer(r'"([A-Za-z_][A-Za-z0-9_:]{1,80})"', open(p, encoding='utf-8', errors='replace').read()):
        out.add(m.group(1))
        out.add(m.group(1).split('::')[-1])
with open(sys.argv[1], 'w') as f:
    f.write(''.join(s + '\n' for s in sorted(out)))
print(len(out))
