#!/usr/bin/env python3
"""Walk PSIN blocks of the form {8 x 0xAA, u32 typeHash, u32 size, data[size]} and print them.
Optionally dump one block's u32 words. Read-only.

usage: psin_blocks.py FILE [HASH_HEX]
"""
import struct, sys

d = open(sys.argv[1], "rb").read()
end = struct.unpack_from(">I", d, 4)[0]
want = int(sys.argv[2], 16) if len(sys.argv) > 2 else None
k = 8
while k + 16 <= end:
    if d[k:k + 8] != b"\xaa" * 8:
        k += 1
        continue
    h, sz = struct.unpack_from("<II", d, k + 8)
    data_off = k + 16
    print("block @0x%05x data@0x%05x type=%08x size=0x%x" % (k, data_off, h, sz))
    if want is not None and h == want:
        for j in range(0, sz, 16):
            w = struct.unpack_from("<4I", d.ljust(data_off + sz + 16, b"\0"), data_off + j)
            print("   +%04x  %s" % (j, " ".join("%08x" % x for x in w)))
    k = data_off + sz
