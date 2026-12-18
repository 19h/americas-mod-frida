#!/usr/bin/env python3
"""List the sections of a RAGE PSO file (PSIN/PMAP/PSCH/STRF/...) and hex-dump regions. Read-only.

usage: pso_sections.py FILE [OFF LEN]...
"""
import struct, sys

d = open(sys.argv[1], "rb").read()
off = 0
while off + 8 <= len(d):
    magic = d[off:off + 4]
    if not magic.isalpha():
        break
    be = struct.unpack_from(">I", d, off + 4)[0]
    le = struct.unpack_from("<I", d, off + 4)[0]
    size = be if be <= len(d) - off else le
    print("%-4s off=0x%05x size=0x%x (be=0x%x le=0x%x)" % (magic.decode(), off, size, be, le))
    if size == 0:
        break
    off += size
args = sys.argv[2:]
for i in range(0, len(args), 2):
    o = int(args[i], 0); n = int(args[i + 1], 0)
    for k in range(o, o + n, 16):
        print("%05x  %s" % (k, d[k:k + 16].hex(" ")))
