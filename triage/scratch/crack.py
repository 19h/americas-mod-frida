#!/usr/bin/env python3
"""Try to crack gameSkeleton hashes with joaat over a candidate dictionary.

Usage: crack.py <skel.json> <wordlist> [<extra wordlist> ...]
Prints the per-hash resolution table as JSON on stdout.
"""
import json, sys


def joaat(s, lower=True):
    h = 0
    for c in s.encode():
        if lower and 65 <= c <= 90:
            c += 32
        h = (h + c) & 0xFFFFFFFF
        h = (h + (h << 10)) & 0xFFFFFFFF
        h ^= h >> 6
    h = (h + (h << 3)) & 0xFFFFFFFF
    h ^= h >> 11
    h = (h + (h << 15)) & 0xFFFFFFFF
    return h


def variants(w):
    yield w
    for p in ('C', 'c', 'fw', 'rage::', 'CNet', 'Net', 'cam', 'aud', 'grc', 'phys', 'Cfw'):
        yield p + w
    for s in ('Manager', 'Mgr', 'System', 'Store', 'Population', 'Interface', 'Wrapper', 'Update', 'Helper'):
        yield w + s
        yield 'C' + w + s


def main():
    d = json.load(open(sys.argv[1]))
    hashes = set()
    for recs in d.values():
        for r in recs:
            if r[0] in ('init', 'shutdown', 'update') and isinstance(r[2], int):
                hashes.add(r[2])
            elif r[0] in ('push', 'dep') and isinstance(r[1], int):
                hashes.add(r[1])
    words = set()
    for path in sys.argv[2:]:
        for line in open(path, errors='replace'):
            w = line.strip()
            if w:
                words.add(w)
    found = {}
    for w in words:
        for v in variants(w):
            for lower in (True, False):
                h = joaat(v, lower)
                if h in hashes and h not in found:
                    found[h] = (v, 'joaat_lower' if lower else 'joaat_exact')
    print(json.dumps({'total': len(hashes), 'cracked': len(found),
                      'map': {hex(k): v for k, v in sorted(found.items())}}, indent=1))


if __name__ == '__main__':
    main()
