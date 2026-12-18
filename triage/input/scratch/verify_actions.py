#!/usr/bin/env python3
"""Two-hash verification of input action names (I-mapping, I-101).

Every action index i has two independent hashes of the same name:
  - table 0x146191240[i]  = joaat(lower(name))        (atStringHash, case-folded)
  - parser enum 0xCE566A0F entry with value i = joaat(name)  (case-sensitive)
A candidate is VERIFIED when both match (about 2^-64 false-positive odds per
candidate). Candidate sources: actions.tsv (sibling I-consumers crack), jcrack hit
files given on the command line (hash<TAB>string), and the dictionaries.

Writes only triage/input/scratch/actions_verified.tsv.
"""
import glob
import os
import sys

ROOT = os.path.dirname(os.path.abspath(__file__))
HC = os.path.join(ROOT, "..", "..", "hashcrack", "dicts")


def joaat(s, fold):
    h = 0
    for c in (s.lower() if fold else s).encode():
        h = (h + c) & 0xFFFFFFFF
        h = (h + (h << 10)) & 0xFFFFFFFF
        h ^= h >> 6
    h = (h + (h << 3)) & 0xFFFFFFFF
    h ^= h >> 11
    h = (h + (h << 15)) & 0xFFFFFFFF
    return h


def main():
    table = [int(x, 16) for x in open(os.path.join(ROOT, "action_table_146191240.txt")).read().split()]
    enum_cs = {}
    with open(os.path.join(ROOT, "enum_ce566a0f.tsv")) as f:
        next(f)
        for line in f:
            _, h, v = line.rstrip("\n").split("\t")
            enum_cs[int(v)] = int(h, 16)
    by_lc = {}
    for i, h in enumerate(table):
        by_lc.setdefault(h, []).append(i)

    cands = {}  # index -> set of (name, source)

    def offer(name, src):
        name = name.strip()
        if not name:
            return
        for variant in {name, name.upper()}:
            for i in by_lc.get(joaat(variant, True), []):
                if joaat(variant, False) == enum_cs.get(i):
                    cands.setdefault(i, set()).add((variant, src))

    with open(os.path.join(ROOT, "actions.tsv")) as f:
        next(f)
        for line in f:
            p = line.rstrip("\n").split("\t")
            if len(p) >= 5 and p[3]:
                offer(p[3], "I-consumers:" + p[4])
    for path in sys.argv[1:]:
        with open(path, errors="replace") as f:
            for line in f:
                p = line.rstrip("\n").split("\t")
                if len(p) >= 2:
                    offer(p[1], "jcrack:" + os.path.basename(path))
    for path in sorted(glob.glob(os.path.join(HC, "*.txt")) + glob.glob(os.path.join(HC, "*.tsv"))):
        base = os.path.basename(path)
        if base.startswith("parts"):
            continue
        with open(path, errors="replace") as f:
            for line in f:
                p = line.rstrip("\n").split("\t")
                name = p[1] if (len(p) >= 2 and len(p[0]) == 8) else p[0]
                offer(name, "dict:" + base)
                if not name.upper().startswith("INPUT_"):
                    offer("INPUT_" + name, "dict:INPUT_+" + base)

    out = os.path.join(ROOT, "actions_verified.tsv")
    n = 0
    with open(out, "w") as f:
        f.write("index\thash_lc\thash_cs\tname\tsource\n")
        for i in range(len(table)):
            c = sorted(cands.get(i, []))
            if c:
                n += 1
            name = c[0][0] if c else ""
            src = ";".join(sorted({s for _, s in c}))
            f.write("%d\t%08x\t%08x\t%s\t%s\n" % (i, table[i], enum_cs.get(i, 0), name, src))
    print("verified", n, "of", len(table), "->", out)


if __name__ == "__main__":
    main()
