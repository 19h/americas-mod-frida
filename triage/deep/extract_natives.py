#!/usr/bin/env python3
"""Extract script-native method bindings from the CodeDumper pseudocode dump.

Pattern (Q-002): within a registrar function
    vT = sub_14143D9F0(a1, a2: 0x<type hash64>)          # script type descriptor by 64-bit hash
    vS = sub_1412879E0(a1: vT, a2: <name hash32>, a3: &sig, a4: &rec)   # find declared member slot
    vH = sub_14165D4B0(a1: (__int64)sub_<impl>, a2: ..., a5: <argc?>u, a6: <flag>, ...)  # native record
    sub_140A10490(a1: qword_149FED3B0, a2: base+slot, a3: vH | 0xFF00080000LL)  # dispatch table store
Usage: extract_natives.py <dump.c> <out.tsv> [cracked.tsv]
"""
import re, sys

dump, out = sys.argv[1], sys.argv[2]
names = {}
if len(sys.argv) > 3:
    for ln in open(sys.argv[3], encoding='utf-8', errors='replace'):
        p = ln.rstrip('\n').split('\t')
        if len(p) > 5 and p[0] != 'hash':
            names[int(p[0], 16)] = (p[1], p[5])

re_fn = re.compile(r'^// --- Function: (\S+) \((0x[0-9A-Fa-f]+)\)')
re_type = re.compile(r'sub_14143D9F0\(a1[^,]*, a2: (0x[0-9A-Fa-f]+)uLL\)')
re_type2 = re.compile(r'= (sub_[0-9A-F]+)\(a1[^,]*, a2: (0x[0-9A-Fa-f]{9,16})uLL\)')
re_sig = re.compile(r'(v\d+) = (\d+);')
re_find = re.compile(r'sub_1412879E0\(a1(?:: [^,]+)?, a2: (-?\d+|0x[0-9A-Fa-f]+)(?:LL|u)?, a3: &?(\w+)')
re_cls = re.compile(r'(?:sub_141C03370|scrThread_FindClassByHash64)\([^;]*?a2: (0x[0-9A-Fa-f]{9,16})uLL')
re_reg = re.compile(r'sub_14165D4B0\(')
re_impl = re.compile(r'a1: \(__int64\)(sub_[0-9A-F]+|\w+)')
re_a5 = re.compile(r'a5: (\d+)u')
re_a6 = re.compile(r'a6: (\d+)')

TARGETS = None
rows = []
cur_fn = None
cur_type = None
pending = None
sigvals = {}
in_reg = False
regbuf = ''
with open(dump, encoding='utf-8', errors='replace') as f:
    for line in f:
        m = re_fn.match(line)
        if m:
            cur_fn = m.group(2); cur_type = None; pending = None; sigvals = {}
            continue
        if 'sub_14143D9F0(' in line:
            m = re_type.search(line)
            if m:
                cur_type = m.group(1)
        if 'sub_141C03370(' in line or 'scrThread_FindClassByHash64(' in line:
            m = re_cls.search(line)
            if m:
                cur_type = m.group(1)
        if ('sub_1412879E0(' in line or 'scrType_FindMember(' in line
                or 'scrClass_FindMethodSlot(' in line):
            line = line.replace('scrType_FindMember(', 'sub_1412879E0(')
            line = line.replace('scrClass_FindMethodSlot(', 'sub_1412879E0(')
            m = re_find.search(line)
            if m:
                h = int(m.group(1), 0) & 0xFFFFFFFF
                pending = (h, sigvals.get(m.group(2)))
        else:
            m = re_sig.search(line)
            if m:
                sigvals[m.group(1)] = int(m.group(2))
        if not in_reg and ('scrNative_RegisterRecord(' in line or 'scrNative_RegisterThunk(' in line):
            line = line.replace('scrNative_RegisterRecord(', 'sub_14165D4B0(').replace(
                'scrNative_RegisterThunk(', 'sub_14165D4B0(')
        if in_reg or re_reg.search(line):
            in_reg = True
            regbuf += line
            if ');' in line:
                in_reg = False
                mi = re_impl.search(regbuf)
                a5 = re_a5.search(regbuf); a6 = re_a6.search(regbuf)
                if pending:
                    h, sig = pending
                    nm, conf = names.get(h, ('', ''))
                    rows.append((cur_fn, cur_type or '', '%08X' % h, nm, conf,
                                 mi.group(1) if mi else '', str(sig) if sig is not None else '',
                                 a5.group(1) if a5 else '', a6.group(1) if a6 else ''))
                pending = None
                regbuf = ''
with open(out, 'w') as o:
    o.write('registrar\ttype_hash64\tmethod_hash32\tname\tname_conf\timpl\tsig_key\ta5\ta6\n')
    for r in rows:
        o.write('\t'.join(r) + '\n')
print(len(rows), 'bindings;', len(set(r[1] for r in rows)), 'types;',
      sum(1 for r in rows if r[3]), 'named')
