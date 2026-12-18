#!/usr/bin/env python3
"""Gap pass 1 (Q-011+): find script natives whose impl reaches the shape-test API
(direct calls only) in the offline dump (same binary as IDB db5572009a4f, F-020).
Reverse BFS from the shape-test entry points up to DEPTH caller levels, then
intersect with natives.tsv impls.  Indirect (vtable) calls are not followed.
Usage: probe_natives.py <dump.c> <natives.tsv> [depth]  -> TSV on stdout:
type_hash64  method_hash32  name  impl  depth  chain(impl->...->api)"""
import re, sys, collections

SHAPE = {
    'sub_1400D0610': 'submit', 'sub_1451AE520': 'ctor0', 'sub_140682E10': 'ctor1',
    'sub_140F0A580': 'ctor2', 'sub_1405CA410': 'ctor4', 'sub_14115F7C0': 'ctor5',
    'sub_144F63EE0': 'ctor6', 'sub_14445BFE0': 'ctor7', 'sub_140DA2E30': 'ctor8',
    'sub_1420F2D90': 'ctor10', 'sub_14086BA80': 'ctor11', 'sub_14010A590': 'ctor12',
    'sub_14544EFC0': 'ctor3?', 'sub_14540D1F0': 'inst2ent',
}
hdr = re.compile(r'^\S.*__fastcall (sub_[0-9A-F]{9})\(|^\S.* (sub_[0-9A-F]{9})\((?:void)?\)$')
call = re.compile(r'(sub_[0-9A-F]{9})\(')

def main():
    dump, nat = sys.argv[1], sys.argv[2]
    depth_max = int(sys.argv[3]) if len(sys.argv) > 3 else 6
    natives = [l.rstrip('\n').split('\t') for l in open(nat)][1:]
    callers = collections.defaultdict(set)
    cur = None
    with open(dump, errors='replace') as f:
        for line in f:
            m = hdr.match(line)
            if m:
                cur = m.group(1) or m.group(2)
                continue
            if cur is None:
                continue
            if line.startswith('// --- End Function'):
                cur = None
                continue
            for c in call.findall(line):
                if c != cur:
                    callers[c].add(cur)
    # reverse BFS: best[fn] = (depth, next_fn_toward_api)
    best = {s: (0, None) for s in SHAPE}
    frontier = list(SHAPE)
    for d in range(1, depth_max + 1):
        nxt = []
        for fn in frontier:
            for c in callers.get(fn, ()):
                if c not in best:
                    best[c] = (d, fn)
                    nxt.append(c)
        frontier = nxt
    for r in natives:
        if len(r) < 6 or r[5] not in best:
            continue
        chain, fn = [], r[5]
        while fn is not None:
            chain.append(fn if fn not in SHAPE else fn + '=' + SHAPE[fn])
            fn = best[fn][1]
        print('\t'.join([r[1], r[2], r[3], r[5], str(best[r[5]][0]), '->'.join(chain)]))

if __name__ == '__main__':
    main()
