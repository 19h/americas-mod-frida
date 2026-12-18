#!/usr/bin/env python3
"""Build a call graph and a per-function string-literal index from the offline CodeDumper dump.

usage: cg_build.py DUMP OUT_EDGES_TSV OUT_STRINGS_TSV

OUT_EDGES_TSV : caller<TAB>callee   (unique pairs; callee = sub_/named function token followed by '(' or used as
                a function-pointer argument 'sub_XXXX' / 'loc_XXXX')
OUT_STRINGS_TSV : function<TAB>string literal (unique pairs, literals up to 160 chars)
"""
import re, sys

dump, out_e, out_s = sys.argv[1:4]
hdr = b"// --- Function: "
tok = re.compile(rb"\b(sub_[0-9A-F]{9}|loc_[0-9A-F]{9}|nullsub_\d+)\b")
lit = re.compile(rb'"((?:[^"\\]|\\.){2,160})"')
edges = set(); strs = set()
cur = None
with open(dump, "rb") as f:
    for line in f:
        if line.startswith(hdr):
            cur = line[len(hdr):].split(b" ")[0].decode()
            continue
        if cur is None or line.startswith(b"//"):
            continue
        for m in tok.finditer(line):
            t = m.group(1).decode()
            if t != cur:
                edges.add((cur, t))
        if b'"' in line:
            for m in lit.finditer(line):
                strs.add((cur, m.group(1).decode("utf-8", "replace")))
with open(out_e, "w") as o:
    for a, b in sorted(edges):
        o.write(f"{a}\t{b}\n")
with open(out_s, "w") as o:
    for a, b in sorted(strs):
        o.write(f"{a}\t{b}\n")
print(len(edges), "edges;", len(strs), "strings")
