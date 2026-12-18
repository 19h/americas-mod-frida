#!/usr/bin/env python3
"""immscan.py <exe> name... : find joaat(name) as LE u32 in executable sections; print VAs."""
import struct, sys, re

def joaat(s):
    h = 0
    for c in s.lower().encode():
        h = (h + c) & 0xffffffff
        h = (h + (h << 10)) & 0xffffffff
        h ^= h >> 6
    h = (h + (h << 3)) & 0xffffffff
    h ^= h >> 11
    h = (h + (h << 15)) & 0xffffffff
    return h

data = open(sys.argv[1], 'rb').read()
pe = struct.unpack_from('<I', data, 0x3c)[0]
nsec = struct.unpack_from('<H', data, pe + 6)[0]
optsz = struct.unpack_from('<H', data, pe + 20)[0]
base = struct.unpack_from('<Q', data, pe + 24 + 24)[0]
secs = []
off = pe + 24 + optsz
for i in range(nsec):
    name, vsz, va, rsz, raw = struct.unpack_from('<8sIIII', data, off + 40 * i)
    ch = struct.unpack_from('<I', data, off + 40 * i + 36)[0]
    if ch & 0x20000000:
        secs.append((va, raw, rsz))
for n in sys.argv[2:]:
    if n.startswith('0x'):
        h = int(n, 16)
    else:
        h = joaat(n)
    pat = struct.pack('<I', h)
    hits = []
    for va, raw, rsz in secs:
        blob = data[raw:raw + rsz]
        hits += [base + va + m.start() for m in re.finditer(re.escape(pat), blob)]
    print(n, hex(h), len(hits), ' '.join(hex(x) for x in hits[:10]))
