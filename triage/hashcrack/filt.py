#!/usr/bin/env python3
"""filt.py <in> <out> [minlen] : keep alphabetic words without apostrophes,
lowercased and deduplicated."""
import sys
mn = int(sys.argv[3]) if len(sys.argv) > 3 else 3
s = set()
for l in open(sys.argv[1], errors='replace'):
    w = l.strip()
    if w.isalpha() and w.isascii() and len(w) >= mn:
        s.add(w.lower())
with open(sys.argv[2], 'w') as f:
    f.write(''.join(w + '\n' for w in sorted(s)))
print(len(s))
