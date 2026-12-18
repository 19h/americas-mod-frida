#!/usr/bin/env python3
"""List call sites of given functions in the offline dump with the enclosing function.

usage: calls.py REGEX [--max N]
REGEX is matched against each pseudocode line (e.g. 'sub_144FF02E0\\(').
Output: enclosing_function<TAB>line_text (stripped, truncated to 260 chars).
"""
import sys, re

DUMP = "/media/null/ares/gta6/ext/early_xmas/game_scarlett_master.exe.c"
args = sys.argv[1:]
mx = 500
if "--max" in args:
    i = args.index("--max"); mx = int(args[i + 1]); del args[i:i + 2]
pat = re.compile(args[0].encode())
hdr = b"// --- Function: "
cur = b"?"
n = 0
with open(DUMP, "rb") as f:
    for line in f:
        if line.startswith(hdr):
            cur = line[len(hdr):].split(b" ")[0]
            continue
        if line.startswith(b"// "):
            continue
        if pat.search(line):
            print("%s\t%s" % (cur.decode(), line.strip()[:260].decode("utf-8", "replace")))
            n += 1
            if n >= mx:
                print("# max reached"); break
