#!/usr/bin/env python3
"""List .rdata/.data addresses holding timing-shaped float/double/int constants (4-byte aligned). Read-only.
Output: label<TAB>va (one per line) for use as xref targets."""
import struct, sys
sys.path.insert(0, __import__("os").path.dirname(__file__))
import pe  # noqa: E402

f32 = {0x3D088889: "1/30f", 0x41F00000: "30.0f", 0x42055555: "33.333f", 0x3C888889: "1/60f",
       0x3D888889: "1/15f", 0x42700000: "60.0f", 0x3C088889: "1/120f", 0x3D08887F: "1/30f-ish",
       0x3D088888: "1/30f-trunc"}
f64 = {struct.unpack("<Q", struct.pack("<d", v))[0]: n for v, n in
       ((1 / 30, "1/30d"), (30.0, "30.0d"), (1 / 60, "1/60d"), (33.333333333333336, "33.333d"), (1000 / 30, "1000/30d"))}
for name, sva, vsz, raw, rsz in pe.secs:
    if name not in (".rdata", ".data"):
        continue
    blob = pe.data[raw:raw + rsz]
    base = pe.BASE + sva
    for off in range(0, len(blob) - 8, 4):
        v = struct.unpack_from("<I", blob, off)[0]
        if v in f32:
            print("%s\t0x%x" % (f32[v], base + off))
        if off % 8 == 0:
            q = struct.unpack_from("<Q", blob, off)[0]
            if q in f64:
                print("%s\t0x%x" % (f64[q], base + off))
