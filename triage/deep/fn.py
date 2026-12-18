#!/usr/bin/env python3
"""Print function bodies from the offline CodeDumper dump (same binary as the IDB).

usage: fn.py ADDR [ADDR...] [--max N] [--grep REGEX]
ADDR is hex (with or without 0x). Matches the header '(0xADDR) ---'.
--grep prints only matching lines (with line numbers relative to function).
"""
import sys, mmap, re

DUMP = "/media/null/ares/gta6/ext/early_xmas/game_scarlett_master.exe.c"

def main():
    args = sys.argv[1:]
    mx, gr = 400, None
    if "--max" in args:
        i = args.index("--max"); mx = int(args[i + 1]); del args[i:i + 2]
    if "--grep" in args:
        i = args.index("--grep"); gr = re.compile(args[i + 1]); del args[i:i + 2]
    with open(DUMP, "rb") as fh:
        mm = mmap.mmap(fh.fileno(), 0, access=mmap.ACCESS_READ)
        for a in args:
            a = a.lower().replace("0x", "").upper()
            hdr = (" (0x%s) ---" % a).encode()
            off = mm.find(hdr)
            if off < 0:
                print("# not found:", a); continue
            off = mm.rfind(b"\n", 0, off) + 1
            end = mm.find(b"\n// --- Function: ", off + 10)
            body = mm[off:end].decode("utf-8", "replace").split("\n")
            if gr:
                print(body[0])
                for k, l in enumerate(body):
                    if gr.search(l):
                        print("%5d: %s" % (k, l[:300]))
                continue
            print("# %d lines" % len(body))
            print("\n".join(l[:400] for l in body[:mx]))
            if len(body) > mx:
                print("# ... truncated %d more lines" % (len(body) - mx))

main()
