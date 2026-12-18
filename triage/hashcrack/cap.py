#!/usr/bin/env python3
"""cap.py <in> <out> : Capitalise each word (first letter upper, rest as-is)."""
import sys
s = []
seen = set()
for l in open(sys.argv[1], errors='replace'):
    w = l.strip()
    if not w:
        continue
    c = w[0].upper() + w[1:]
    if c not in seen:
        seen.add(c)
        s.append(c)
with open(sys.argv[2], 'w') as f:
    f.write(''.join(w + '\n' for w in s))
print(len(s))
