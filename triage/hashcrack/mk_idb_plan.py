#!/usr/bin/env python3
"""mk_idb_plan.py <cracked.tsv> <targets.tsv> <scan_prefix> <out_plan.tsv>

Emit IDB comment operations for confirmed and plausible cracks only:
  ea<TAB>kind<TAB>text      kind: site (repeatable comment at an instruction/data)
                                  func (repeatable function comment)
skel_*  : every registration call site + the registered function
pool/thread/api : every call site passing that hash in that callee slot
cmp     : every compare site with that immediate
reflect : the type-descriptor stub (data) and the registering call site
classid : the vtable anchor when known
Text: 'joaat 0xHASH = Name [H-ref, tier]'.
"""
import sys, collections, re

CR, TG, PFX, OUT = sys.argv[1:5]

HELP = {'skel_init': ('141bb1cf0', '2'), 'skel_shutdown': ('141bb1c30', '2'), 'skel_update': ('141bb1b00', '2'),
        'skel_group': ('141bb1b60', '1'), 'skel_dep': ('141bb1bd0', '2'), 'pool': ('1450cef40', '3'),
        'thread': ('141ad0fd0', '6')}

good = {}
for l in open(CR):
    p = l.rstrip('\n').split('\t')
    if p[0] == 'hash' or p[5] not in ('confirmed', 'plausible'):
        continue
    m = re.match(r'p(\d+)', p[6])
    ref = 'H-003' if m and int(m.group(1)) <= 5 else 'H-004'
    good[(p[0], p[2])] = (p[1].split('|')[0], p[5], ref, p[10])

# all call sites per (callee, slot, value)
sites = collections.defaultdict(list)
lea1 = {}
for l in open(PFX + '.calls.tsv'):
    s, c, sl, k, v = l.rstrip('\n').split('\t')
    if k == 'imm':
        sites[(c, sl, '%08x' % (int(v, 16) & 0xFFFFFFFF))].append(s)
    elif sl == '1' and k == 'lea':
        lea1[s] = v
cmps = collections.defaultdict(list)
for l in open(PFX + '.cmps.tsv'):
    s, fn, v = l.rstrip('\n').split('\t')
    cmps['%08x' % int(v, 16)].append(s)

ops = []
for l in open(TG):
    p = l.rstrip('\n').split('\t')
    if p[0] == 'hash':
        continue
    h, cat, anc, ns, ctx = p
    g = good.get((h, cat))
    if not g:
        continue
    name, tier, ref, _ = g
    text = f'joaat 0x{h.upper()} = {name} [{ref}, {tier}]'
    if cat in HELP:
        callee, slot = HELP[cat]
        for s in sites.get((callee, slot, h), [anc]):
            ops.append((s, 'site', text))
            if cat.startswith('skel') and s in lea1:
                ops.append((lea1[s], 'func', text))
    elif cat == 'api':
        m = re.match(r'arg(\d+) of sub_([0-9A-F]+)', ctx)
        for s in sites.get((m.group(2).lower(), m.group(1), h), [anc]):
            ops.append((s, 'site', text))
    elif cat == 'cmp':
        for s in cmps.get(h, [anc]):
            ops.append((s, 'site', text))
    elif cat == 'reflect':
        m = re.match(r'typeDesc stub ([0-9a-f]+)\+16', ctx)
        if m:
            ops.append((m.group(1), 'site', text + ' (type descriptor stub, hash at +16)'))
        ops.append((anc, 'site', text))
    elif cat == 'classid' and anc != '0':
        ops.append((anc, 'site', text + ' (IsClassId)'))
seen = set()
with open(OUT, 'w') as f:
    for ea, kind, text in ops:
        k = (ea, kind, text)
        if k in seen:
            continue
        seen.add(k)
        f.write(f'{ea}\t{kind}\t{text}\n')
print('ops', len(seen))
