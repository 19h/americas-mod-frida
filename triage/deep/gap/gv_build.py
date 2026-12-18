#!/usr/bin/env python3
"""Index global-data references per function from the offline CodeDumper dump.

usage: gv_build.py DUMP OUT_TSV
OUT_TSV: function<TAB>global-token (qword_/dword_/xmmword_/ymmword_/byte_/word_/unk_/off_/g_* names), unique pairs.
Only pseudocode lines are scanned (dump comment lines starting with // are skipped).
"""
import re, sys

dump, out = sys.argv[1:3]
hdr = b"// --- Function: "
tok = re.compile(rb"\b((?:qword|dword|xmmword|ymmword|byte|word|unk|off|stru)_[0-9A-F]{9})\b")
pairs = set(); cur = None
with open(dump, "rb") as f:
    for line in f:
        if line.startswith(hdr):
            cur = line[len(hdr):].split(b" ")[0].decode(); continue
        if cur is None or line.startswith(b"//"):
            continue
        for m in tok.finditer(line):
            pairs.add((cur, m.group(1).decode()))
with open(out, "w") as o:
    for a, b in sorted(pairs):
        o.write(f"{a}\t{b}\n")
print(len(pairs))
