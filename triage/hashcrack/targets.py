#!/usr/bin/env python3
"""Build the joaat target set from scan.calls.tsv / scan.cmps.tsv.

usage: targets.py <exe> <scan_prefix> <out_targets.tsv> <out_callees.tsv>
targets.tsv: hash  category  anchor(first site)  nsites  context
callees.tsv: callee slot n_imm n_hashlike n_distinct  (hash-keyed API candidates)
"""
import sys, collections, struct
import pefile

EXE, PFX, OUT, OUTC = sys.argv[1:5]

KNOWN = {  # callee -> (slot, category, description)
    0x141bb1cf0: (2, 'skel_init', 'gameSkeleton_RegisterInitSystem(fn,hash,deps)'),
    0x141bb1c30: (2, 'skel_shutdown', 'gameSkeleton_RegisterShutdownSystem(fn,hash)'),
    0x141bb1b00: (2, 'skel_update', 'gameSkeleton_RegisterUpdateSystem(fn,hash)'),
    0x141bb1b60: (1, 'skel_group', 'gameSkeleton_PushUpdateGroup(hash)'),
    0x141bb1bd0: (2, 'skel_dep', 'gameSkeleton_AddDependency(sd,hash,mask)'),
    0x1450cef40: (3, 'pool', 'fwConfig_GetSizeOfPool(cfg,n,hash,def)'),
    0x141ad0fd0: (6, 'thread', 'sysIpcCreateThread(...,cfgHash,...)'),
}
REFLECT = 0x140c884b0


def hashlike(v):
    if v > 0xFFFFFFFF or v < 0x100000:
        return False
    pc = bin(v).count('1')
    if not 8 <= pc <= 24:
        return False
    # exclude common float bit patterns with short mantissas
    if (v & 0xFFFF) == 0 or (v & 0xFFFFF) == 0:
        return False
    return True


def main():
    pe = pefile.PE(EXE, fast_load=True)
    base = pe.OPTIONAL_HEADER.ImageBase

    def rd32(va):
        try:
            return struct.unpack('<I', pe.get_data(va - base, 4))[0]
        except Exception:
            return None

    per = collections.defaultdict(list)   # (callee,slot) -> [(site,val,kind)]
    for line in open(PFX + '.calls.tsv'):
        site, callee, slot, kind, val = line.rstrip('\n').split('\t')
        per[(int(callee, 16), int(slot))].append((int(site, 16), int(val, 16), kind))

    tgt = {}  # (hash,category) -> [first_site, n, ctx]

    def add(h, cat, site, ctx):
        k = (h, cat)
        if k in tgt:
            tgt[k][1] += 1
        else:
            tgt[k] = [site, 1, ctx]

    for callee, (slot, cat, desc) in KNOWN.items():
        for site, val, kind in per.get((callee, slot), []):
            if kind == 'imm':
                add(val & 0xFFFFFFFF, cat, site, desc)
    # reflection descriptors: stub+16 dword
    for site, val, kind in per.get((REFLECT, 1), []):
        if kind == 'lea':
            h = rd32(val + 16)
            if h:
                add(h, 'reflect', site, f'typeDesc stub {val:x}+16')
    # generic hash-keyed APIs
    rows = []
    for (callee, slot), lst in per.items():
        imms = [v for s, v, k in lst if k == 'imm']
        hl = [v for v in imms if hashlike(v)]
        d = len(set(hl))
        rows.append((callee, slot, len(imms), len(hl), d))
        if callee in KNOWN or callee == REFLECT:
            continue
        if d >= 4 and len(hl) >= 0.7 * len(imms):
            for s, v, k in lst:
                if k == 'imm' and hashlike(v):
                    add(v, 'api', s, f'arg{slot} of sub_{callee:X}')
    for line in open(PFX + '.cmps.tsv'):
        site, fn, val = line.rstrip('\n').split('\t')
        v = int(val, 16)
        if hashlike(v):
            add(v, 'cmp', int(site, 16), f'cmp in sub_{int(fn,16):X}')
    for extra in sys.argv[5:]:
        for line in open(extra):
            p = line.rstrip('\n').split('\t')
            if len(p) >= 4:
                add(int(p[0], 16), p[1], int(p[2], 16), p[3])
    with open(OUT, 'w') as f:
        f.write('hash\tcategory\tanchor\tnsites\tcontext\n')
        for (h, cat), (site, n, ctx) in sorted(tgt.items(), key=lambda kv: (kv[0][1], kv[0][0])):
            f.write(f'{h:08x}\t{cat}\t{site:x}\t{n}\t{ctx}\n')
    rows.sort(key=lambda r: -r[4])
    with open(OUTC, 'w') as f:
        f.write('callee\tslot\tn_imm\tn_hashlike\tn_distinct\n')
        for r in rows:
            if r[4] >= 4:
                f.write(f'{r[0]:x}\t{r[1]}\t{r[2]}\t{r[3]}\t{r[4]}\n')
    cnt = collections.Counter(c for (h, c) in tgt)
    print(dict(cnt), 'unique hashes', len({h for h, c in tgt}))


main()
