#!/usr/bin/env python3
"""Statically extract the reflection/parser type table from game_scarlett_master.exe.

The layout follows V-001..V-003 (findings.md):
  stub (in .data, passed as rcx to 0x140C884B0):
    +0  u64 cached runtime descriptor (0 in file)
    +8  u64 ptr -> signature blob
    +16 u32 type name hash (case-preserving joaat)
    +20 u32 size
    +24 u16 flags   (bits 7..9: log2 align; bit 10,11,14,15 misc, see V-002)
    +26 u32 member_offset[n]
  signature blob:
    +0 u8 flags (bit1: base ptr present, bit2: extra list present)
    +1 u16 n_members
    +3 u16 rec_off[n]   (relative to blob start)
    then if flags&2: u64 base_ptr
    then if flags&4: u64 X, u64 list[...]
  member record (at blob+rec_off[i]):
    +16 u64 offset (patched at runtime from stub)
    +24 u32 member name hash (case-preserving joaat)
    +28 u8 kind (0..0x28, indexes byte_1466DE9D2[3*kind])

usage: refl_extract.py <exe> <scan.calls.tsv> <names.tsv,...> <out_types.tsv> <out_members.tsv>
names files: tsv with hash(hex)<tab>name in the first two columns (header lines skipped)
"""
import sys, struct
import pefile

EXE, SCAN, NAMES, OUT_T, OUT_M = sys.argv[1:6]
REFLECT = '140c884b0'

pe = pefile.PE(EXE, fast_load=True)
base = pe.OPTIONAL_HEADER.ImageBase
secs = [(base + s.VirtualAddress, s.Misc_VirtualSize, s.PointerToRawData, s.SizeOfRawData) for s in pe.sections]
raw = open(EXE, 'rb').read()


def rd(va, n):
    for v, vs, p, rs in secs:
        if v <= va and va + n <= v + vs:
            off = va - v
            if off + n <= rs:
                return raw[p + off:p + off + n]
            return None  # uninitialised (bss part)
    return None


def u8(va):
    b = rd(va, 1); return b[0] if b else None
def u16(va):
    b = rd(va, 2); return struct.unpack('<H', b)[0] if b else None
def u32(va):
    b = rd(va, 4); return struct.unpack('<I', b)[0] if b else None
def u64(va):
    b = rd(va, 8); return struct.unpack('<Q', b)[0] if b else None


names = {}
for fn in NAMES.split(','):
    for line in open(fn, encoding='utf-8', errors='replace'):
        p = line.rstrip('\n').split('\t')
        if len(p) < 2:
            continue
        try:
            h = int(p[0], 16)
        except ValueError:
            continue
        names.setdefault(h, p[1])

stubs = set()
for line in open(SCAN):
    site, callee, slot, kind, val = line.rstrip('\n').split('\t')
    if callee == REFLECT and slot == '1' and kind == 'lea':
        stubs.add(int(val, 16))

stub_by_va = {}
ot = open(OUT_T, 'w')
om = open(OUT_M, 'w')
ot.write('stub\tname_hash\tname\tsize\talign\tflags24\tsig\tsig_flags\tn_members\tbase_ptr\tbase_name\textra_ptr\tstatus\n')
om.write('stub\ttype_name\tidx\toffset\tmember_hash\tmember_name\tkind\tb29\tb30\tb31\trec_va\trec_hex40\n')
rows = []
for s in sorted(stubs):
    sig = u64(s + 8)
    h = u32(s + 16)
    size = u32(s + 20)
    fl = u16(s + 24)
    if None in (sig, h, size, fl):
        rows.append((s, None)); continue
    align = 1 << ((fl >> 7) & 7)
    sf = u8(sig)
    if sf is None:
        rows.append((s, dict(h=h, size=size, align=align, fl=fl, sig=sig, status='sig_bss')))
        continue
    n = u16(sig + 1)
    recs = []
    for i in range(n):
        ro = u16(sig + 3 + 2 * i)
        rva = sig + ro
        recs.append(rva)
    tail = sig + 3 + 2 * n
    basep = u64(tail) if sf & 2 else None
    extra = u64(tail + 4 * (sf & 2)) if sf & 4 else None
    rows.append((s, dict(h=h, size=size, align=align, fl=fl, sig=sig, sf=sf, n=n, recs=recs, basep=basep, extra=extra, status='ok')))
    stub_by_va[s] = h

for s, d in rows:
    if d is None:
        ot.write(f'{s:x}\t\t\t\t\t\t\t\t\t\t\t\tunreadable\n'); continue
    nm = names.get(d['h'], '')
    if d['status'] != 'ok':
        ot.write(f"{s:x}\t{d['h']:08x}\t{nm}\t{d['size']}\t{d['align']}\t{d['fl']:04x}\t{d['sig']:x}\t\t\t\t\t\t{d['status']}\n")
        continue
    bp = d['basep']
    bname = ''
    if bp:
        bh = stub_by_va.get(bp)
        if bh is not None:
            bname = names.get(bh, f'{bh:08x}')
    ot.write(f"{s:x}\t{d['h']:08x}\t{nm}\t{d['size']}\t{d['align']}\t{d['fl']:04x}\t{d['sig']:x}\t{d['sf']:02x}\t{d['n']}\t{bp or 0:x}\t{bname}\t{d['extra'] or 0:x}\tok\n")
    for i, rva in enumerate(d['recs']):
        off = u32(s + 26 + 4 * i)
        rec = rd(rva, 40) or b''
        mh = u32(rva + 24)
        kind = u8(rva + 28)
        b29, b30, b31 = u8(rva + 29), u8(rva + 30), u8(rva + 31)
        mn = names.get(mh, '') if mh is not None else ''
        om.write(f"{s:x}\t{nm or format(d['h'],'08x')}\t{i}\t{off if off is not None else ''}\t{(mh or 0):08x}\t{mn}\t{kind}\t{b29}\t{b30}\t{b31}\t{rva:x}\t{rec.hex()}\n")
ot.close(); om.close()
print('stubs', len(stubs), 'ok', sum(1 for _, d in rows if d and d['status'] == 'ok'))
