#!/usr/bin/env python3
"""Crack the 858-entry input-action hash table at 0x146191240 (I-consumers, I-20x).

Inputs (read-only): table hex dump (argv[1], whitespace-separated u32 hex as printed
from IDA), dictionaries under triage/hashcrack/dicts, harvested archive tokens
(argv[2]), cracked.tsv.  Output: triage/input/scratch/actions.tsv (index, hash, name,
method).  joaat over the lower-cased string (RAGE atStringHash).
"""
import sys, os, itertools

ROOT = '/media/null/ares/gta6/mod/triage'
OUT = os.path.join(ROOT, 'input/scratch/actions.tsv')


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


def main():
    table = [int(x, 16) for x in open(sys.argv[1]).read().split()]
    want = {h: i for i, h in enumerate(table)}
    found = {}

    def try_name(n, how):
        h = joaat(n)
        if h in want and h not in found:
            found[h] = (n, how)

    # 1. archive tokens and known identifier dictionaries
    import re
    rx = re.compile(rb'(?i)\binput_[a-z0-9_]{2,60}')
    for dp, _, fns in os.walk(sys.argv[2]):
        for fn in fns:
            with open(os.path.join(dp, fn), 'rb') as fh:
                for m in set(rx.findall(fh.read())):
                    try_name(m.decode().upper(), 'archive-token')
    for fn in ('ident.txt', 'ident_exe.txt'):
        for line in open(os.path.join(ROOT, 'hashcrack/dicts', fn), errors='ignore'):
            n = line.strip()
            if n:
                try_name(n, 'dict:' + fn)
                if not n.upper().startswith('INPUT_'):
                    try_name('INPUT_' + n, 'dict:INPUT_+' + fn)
    extra = os.path.join(ROOT, 'input/scratch/extra_names.txt')
    if os.path.exists(extra):
        for line in open(extra):
            n = line.strip()
            if n:
                try_name(n, 'manual-list')
                if not n.upper().startswith('INPUT_'):
                    try_name('INPUT_' + n, 'manual-list')
    # 2. INPUT_ + one/two/three parts
    parts = [p.strip().upper() for p in open(os.path.join(ROOT, 'hashcrack/dicts/parts_top2000.txt')) if p.strip()]
    small = parts[:400]
    for a in parts:
        try_name('INPUT_' + a, 'parts1')
    for a in parts:
        for b in parts:
            try_name('INPUT_%s_%s' % (a, b), 'parts2')
    for a in small:
        for b in small:
            for c in small[:150]:
                try_name('INPUT_%s_%s_%s' % (a, b, c), 'parts3')
    # 3. anything already in cracked.tsv
    for line in open(os.path.join(ROOT, 'hashcrack/cracked.tsv')):
        f = line.rstrip('\n').split('\t')
        if len(f) > 2:
            try:
                h = int(f[0], 16)
            except ValueError:
                continue
            if h in want and h not in found:
                found[h] = (f[1], 'cracked.tsv(' + f[5] + ')')
    with open(OUT, 'w') as o:
        o.write('index\tslot_off\thash\tname\tmethod\n')
        for i, h in enumerate(table):
            n, how = found.get(h, ('', ''))
            o.write('%d\t0x%X\t%08x\t%s\t%s\n' % (i, 0x2A50 + 4 * i, h, n, how))
    print('cracked', len(found), 'of', len(table))


if __name__ == '__main__':
    main()
