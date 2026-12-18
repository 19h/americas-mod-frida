#!/usr/bin/env python3
"""Extract functions from the offline CodeDumper dump by address.

usage: dumpfn.py [--max N] [--code-only] ADDR [ADDR...]
The first run builds an index (address -> byte offset) next to this script.
"""
import os, re, sys, struct, bisect

DUMP = '/media/null/ares/gta6/ext/early_xmas/game_scarlett_master.exe.c'
IDX = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'dump_index.bin')
HDR = re.compile(rb'^// --- Function: \S+ \(0x([0-9A-Fa-f]+)\) ---')


def build():
    out = []
    with open(DUMP, 'rb') as f:
        off = 0
        for line in f:
            if line.startswith(b'// --- Function:'):
                m = HDR.match(line)
                if m:
                    out.append((int(m.group(1), 16), off))
            off += len(line)
    out.sort()
    with open(IDX, 'wb') as g:
        for a, o in out:
            g.write(struct.pack('<QQ', a, o))


def load():
    if not os.path.exists(IDX):
        build()
    data = open(IDX, 'rb').read()
    n = len(data) // 16
    addrs = []
    offs = []
    for i in range(n):
        a, o = struct.unpack_from('<QQ', data, i * 16)
        addrs.append(a)
        offs.append(o)
    return addrs, offs


def main():
    args = sys.argv[1:]
    mx = 120
    code_only = False
    while args and args[0].startswith('--'):
        if args[0] == '--out':
            sys.stdout = open(args[1], 'w'); args = args[2:]
        elif args[0] == '--file':
            args = args[2:] + open(args[1]).read().split()
        elif args[0] == '--max':
            mx = int(args[1]); args = args[2:]
        elif args[0] == '--code-only':
            code_only = True; args = args[1:]
        else:
            break
    addrs, offs = load()
    with open(DUMP, 'rb') as f:
        for s in args:
            a = int(s, 16)
            i = bisect.bisect_left(addrs, a)
            if i >= len(addrs) or addrs[i] != a:
                print('### %x not found' % a)
                continue
            f.seek(offs[i])
            end = offs[i + 1] if i + 1 < len(offs) else None
            n = 0
            print('### %x' % a)
            while True:
                if end is not None and f.tell() >= end:
                    break
                line = f.readline()
                if not line:
                    break
                t = line.decode('utf-8', 'replace').rstrip('\n')
                if code_only and (t.startswith('// incoming') or t.startswith('// outgoing') or t.startswith('// offset') or t.startswith('// Incoming') or t.startswith('// Outgoing') or t.startswith('// --- End') or t.startswith('// D:') or not t.strip()):
                    continue
                if code_only and (t.startswith('// @') or t.startswith('//   ') or t.startswith('#PTN') or t.lstrip().startswith('// G:') or t.lstrip().startswith('// E:') or t.lstrip().startswith('// A:') or t.lstrip().startswith('// I:') or t.lstrip().startswith('// R:')):
                    continue
                print(t)
                n += 1
                if n >= mx:
                    print('... (truncated)')
                    break


if __name__ == '__main__':
    main()
