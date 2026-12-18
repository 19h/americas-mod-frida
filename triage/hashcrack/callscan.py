#!/usr/bin/env python3
"""Linear-sweep call-argument scanner for game_scarlett_master.exe.

For every direct call, record immediates / lea targets that were loaded into
argument slots (rcx, rdx, r8, r9, [rsp+20h..48h]) earlier in the same basic
block.  Function starts come from .pdata so the sweep stays aligned.
Also records every `cmp r32/m32, imm32` immediate (switch-on-hash patterns).

usage: callscan.py <exe> <out_prefix> [nproc]
writes <out_prefix>.calls.tsv : site callee argslot kind value
       <out_prefix>.cmps.tsv  : site func value
"""
import sys, os, struct, multiprocessing as mp
import pefile
from capstone import Cs, CS_ARCH_X86, CS_MODE_64
from capstone.x86 import X86_OP_IMM, X86_OP_MEM, X86_OP_REG, X86_REG_RSP, X86_REG_RIP, X86_REG_INVALID

EXE = sys.argv[1]
OUT = sys.argv[2]
NP = int(sys.argv[3]) if len(sys.argv) > 3 else 16

ARGREG = {}
for names, slot in ((('rcx', 'ecx', 'cx', 'cl'), 1), (('rdx', 'edx', 'dx', 'dl'), 2),
                    (('r8', 'r8d', 'r8w', 'r8b'), 3), (('r9', 'r9d', 'r9w', 'r9b'), 4)):
    for n in names:
        ARGREG[n] = slot
STACKSLOT = {0x20: 5, 0x28: 6, 0x30: 7, 0x38: 8, 0x40: 9, 0x48: 10}
TERM = {'jmp', 'ret', 'retn', 'int3', 'ud2'}


def load():
    pe = pefile.PE(EXE, fast_load=True)
    base = pe.OPTIONAL_HEADER.ImageBase
    text = None
    for s in pe.sections:
        if s.Name.rstrip(b'\0') == b'.text':
            text = (base + s.VirtualAddress, s.get_data())
    pd = None
    for s in pe.sections:
        if s.Name.rstrip(b'\0') == b'.pdata':
            pd = s.get_data()
    starts = set()
    for i in range(0, len(pd) - 11, 12):
        b, e, u = struct.unpack_from('<III', pd, i)
        if b == 0:
            continue
        starts.add((base + b, base + e))
    return base, text, sorted(starts)


G = {}


def work(chunk):
    tbase, tdata = G['tbase'], G['tdata']
    md = Cs(CS_ARCH_X86, CS_MODE_64)
    md.detail = True
    calls, cmps = [], []
    for (fs, fe) in chunk:
        off = fs - tbase
        if off < 0 or fe - tbase > len(tdata):
            continue
        state = {}
        for ins in md.disasm(tdata[off:fe - tbase], fs):
            m = ins.mnemonic
            ops = ins.operands
            if m == 'call':
                if ops and ops[0].type == X86_OP_IMM:
                    tgt = ops[0].imm
                    for slot, (kind, val) in state.items():
                        calls.append(f'{ins.address:x}\t{tgt:x}\t{slot}\t{kind}\t{val:x}\n')
                state = {}
                continue
            if m in TERM or m.startswith('j'):
                state = {}
                continue
            if m == 'cmp' and len(ops) == 2 and ops[1].type == X86_OP_IMM and ops[1].size == 4:
                v = ops[1].imm & 0xFFFFFFFF
                if v > 0xFFFF:
                    cmps.append(f'{ins.address:x}\t{fs:x}\t{v:x}\n')
            if len(ops) == 2 and m in ('mov', 'lea'):
                d, s = ops
                slot = None
                if d.type == X86_OP_REG:
                    slot = ARGREG.get(ins.reg_name(d.reg))
                elif d.type == X86_OP_MEM and d.mem.base == X86_REG_RSP and d.mem.index == X86_REG_INVALID:
                    slot = STACKSLOT.get(d.mem.disp)
                if slot is not None:
                    if m == 'mov' and s.type == X86_OP_IMM:
                        state[slot] = ('imm', s.imm & 0xFFFFFFFFFFFFFFFF)
                    elif m == 'lea' and s.type == X86_OP_MEM and s.mem.base == X86_REG_RIP:
                        state[slot] = ('lea', ins.address + ins.size + s.mem.disp)
                    else:
                        state.pop(slot, None)
                    continue
            # any other write to an arg reg invalidates it (approximate: first operand register)
            if ops and ops[0].type == X86_OP_REG:
                sl = ARGREG.get(ins.reg_name(ops[0].reg))
                if sl is not None:
                    state.pop(sl, None)
    return ''.join(calls), ''.join(cmps)


def main():
    base, (tbase, tdata), funcs = load()
    funcs = [f for f in funcs if tbase <= f[0] < tbase + len(tdata)]
    n = max(1, len(funcs) // (NP * 8))
    G['tbase'], G['tdata'] = tbase, tdata
    chunks = [funcs[i:i + n] for i in range(0, len(funcs), n)]
    with mp.get_context('fork').Pool(NP) as pool, open(OUT + '.calls.tsv', 'w') as fc, open(OUT + '.cmps.tsv', 'w') as fm:
        for c, m in pool.imap_unordered(work, chunks):
            fc.write(c)
            fm.write(m)
    print('functions', len(funcs))


if __name__ == '__main__':
    main()
