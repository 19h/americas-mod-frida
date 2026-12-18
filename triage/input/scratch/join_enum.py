#!/usr/bin/env python3
"""Join a dumped parser-enum TSV (idx, hash, value) against name dictionaries.

Usage: join_enum.py enum.tsv [dict.tsv|names.txt ...]
Dictionary inputs: TSV with "<hex hash>\t<name>" or plain name lists (hashed
here with joaat over the lower-cased name, as RAGE parser enum names are).
Prints idx, hash, value, name, source. Writes nothing.
"""
import sys


def joaat(s):
    h = 0
    for c in s.lower().encode():
        h = (h + c) & 0xFFFFFFFF
        h = (h + (h << 10)) & 0xFFFFFFFF
        h ^= h >> 6
    h = (h + (h << 3)) & 0xFFFFFFFF
    h ^= h >> 11
    h = (h + (h << 15)) & 0xFFFFFFFF
    return h


def load(path):
    out = {}
    with open(path, errors="replace") as f:
        for line in f:
            line = line.rstrip("\n")
            if not line:
                continue
            parts = line.split("\t")
            if len(parts) >= 2 and len(parts[0]) == 8:
                try:
                    out[int(parts[0], 16)] = parts[1]
                    continue
                except ValueError:
                    pass
            name = parts[0].strip()
            if name:
                out.setdefault(joaat(name), name)
    return out


def main():
    rows = []
    with open(sys.argv[1]) as f:
        next(f)
        for line in f:
            i, h, v = line.split("\t")
            rows.append((int(i), int(h, 16), int(v)))
    names = {}
    srcs = {}
    for p in sys.argv[2:]:
        d = load(p)
        for k, v in d.items():
            if k not in names:
                names[k] = v
                srcs[k] = p.rsplit("/", 1)[-1]
    hit = 0
    for i, h, v in rows:
        n = names.get(h, "")
        if n:
            hit += 1
        print("%d\t%08x\t%d\t%s\t%s" % (i, h, v, n, srcs.get(h, "")))
    print("# hits %d / %d" % (hit, len(rows)), file=sys.stderr)


if __name__ == "__main__":
    main()
