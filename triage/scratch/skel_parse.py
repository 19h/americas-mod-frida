#!/usr/bin/env python3
"""Parse gameSkeleton registration calls out of the CodeDumper dump.

Usage: skel_parse.py <dump.c> <out.json>
Emits, per registering function, the ordered list of skeleton operations.
"""
import json, re, sys

HELPERS = {
    'sub_141BB1CF0': 'init',       # (fn, hash, hasDeps) -> sysdata
    'sub_141BB1C30': 'shutdown',   # (fn, hash)
    'sub_141BB1BD0': 'dep',        # (sysdata, depHash, mask)
    'sub_141BB1B00': 'update',     # (fn, hash)
    'sub_141BB1B60': 'push',       # (groupHash)
    'sub_14589F3D0': 'pop',
    'sub_14589F1F0': 'mode',       # (updateType)
}
func_re = re.compile(r'^// --- Function: (\S+) \((0x[0-9A-F]+)\) ---')
call_re = re.compile(r'(sub_141BB1CF0|sub_141BB1C30|sub_141BB1BD0|sub_141BB1B00|sub_141BB1B60|sub_14589F3D0|sub_14589F1F0)\(([^;]*)\);')
lvl_re = re.compile(r'(LODWORD\()?qword_147127460\)? = (0x[0-9A-Fa-f]+|\d+)(LL)?;')
shut_re = re.compile(r'dword_147127468 = (0x[0-9A-Fa-f]+|-?\d+)u?;')


def num(s):
    s = s.strip().rstrip('uLl')
    s = s.replace('(unsigned int)', '').replace('(int)', '')
    try:
        v = int(s, 0)
    except ValueError:
        return s
    return v & 0xFFFFFFFF


def args(s):
    out = []
    for a in re.split(r',\s*(?=a\d+:)', s):
        a = a.split(':', 1)[1].strip() if ':' in a else a.strip()
        m = re.search(r'(sub_[0-9A-F]+|nullsub_\d+)', a)
        out.append(m.group(1) if m and '(__int64)' in a else a)
    return out


def main():
    res = {}
    cur = None
    with open(sys.argv[1], 'r', errors='replace') as f:
        for line in f:
            m = func_re.match(line)
            if m:
                cur = m.group(1)
                continue
            if cur is None or line.lstrip().startswith('//'):
                continue
            if cur in HELPERS:
                continue
            for m in lvl_re.finditer(line):
                res.setdefault(cur, []).append(('level', m.group(0)))
            for m in shut_re.finditer(line):
                res.setdefault(cur, []).append(('shutmask', m.group(1)))
            for m in call_re.finditer(line):
                kind = HELPERS[m.group(1)]
                a = args(m.group(2)) if m.group(2) else []
                if kind in ('init', 'shutdown', 'update'):
                    rec = (kind, a[0], num(a[1]) if len(a) > 1 else None) + ((a[2],) if len(a) > 2 else ())
                elif kind == 'dep':
                    rec = (kind, num(a[1]) if len(a) > 1 else None)
                elif kind in ('push', 'mode'):
                    rec = (kind, num(a[0]) if a else None)
                else:
                    rec = (kind,)
                res.setdefault(cur, []).append(rec)
    json.dump(res, open(sys.argv[2], 'w'), indent=0)
    for k, v in res.items():
        print(k, len(v))


if __name__ == '__main__':
    main()
