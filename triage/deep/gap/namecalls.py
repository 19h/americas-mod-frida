#!/usr/bin/env python3
"""Extract name arguments passed to name-keyed render functions from the offline dump.

usage: namecalls.py DUMP OUT_TSV FUNC [FUNC...]
OUT_TSV: callee<TAB>caller<TAB>first string literal or hex constant arg<TAB>assignment target (if 'X = callee(')<TAB>line
"""
import re, sys

dump, out, funcs = sys.argv[1], sys.argv[2], sys.argv[3:]
hdr = b"// --- Function: "
pat = re.compile(rb"\b(" + b"|".join(f.encode() for f in funcs) + rb")\(")
lit = re.compile(rb'"((?:[^"\\]|\\.){1,120})"')
hexc = re.compile(rb"\b(0x[0-9A-Fa-f]{6,8})\b|\b(\d{6,10})u?\b")
asg = re.compile(rb"([A-Za-z_][\w.\[\]+* ()&>-]{0,80}?)\s=\s[^=]*$")
cur = b"?"; rows = []
with open(dump, "rb") as f:
    for line in f:
        if line.startswith(hdr):
            cur = line[len(hdr):].split(b" ")[0]; continue
        if line.startswith(b"//"):
            continue
        m = pat.search(line)
        if not m:
            continue
        tail = line[m.end():]
        s = lit.search(tail)
        arg = s.group(1) if s else b""
        if not arg:
            h = hexc.search(tail)
            if h:
                arg = h.group(1) or h.group(2)
        pre = line[:m.start()]
        a = asg.search(pre)
        tgt = a.group(1).strip() if a else b""
        rows.append(b"\t".join([m.group(1), cur, arg, tgt, line.strip()[:200]]).decode("utf-8", "replace"))
with open(out, "w") as o:
    o.write("\n".join(rows) + "\n")
print(len(rows))
