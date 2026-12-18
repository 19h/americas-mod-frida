#!/usr/bin/env python3
"""List streaming modules: functions that install the strStreamingModule base
vtable (off_14658FE50) or call the base ctor sub_1419CA0B0, with the string
literals in the same function and the target global.

Usage: modules.py <dump.c>
"""
import re, sys

func_re = re.compile(r'^// --- Function: (\S+) \((0x[0-9A-F]+)\) ---')
end_re = re.compile(r'^// --- End Function:')


def main():
    cur = None
    body = []
    out = []
    with open(sys.argv[1], 'r', errors='replace') as f:
        for line in f:
            m = func_re.match(line)
            if m:
                cur, body = m.group(1), []
                continue
            if cur is None:
                continue
            if end_re.match(line):
                text = ''.join(body)
                if ('off_14658FE50' in text or 'sub_1419CA0B0(' in text) and cur != 'sub_1419CA0B0':
                    gl = re.findall(r'(qword_[0-9A-F]+) = \(__int64\)&off_14658FE50', text)
                    gl += re.findall(r'sub_1419CA0B0\(a1: &?\(?[^,]*?(qword_[0-9A-F]+|unk_[0-9A-F]+)', text)
                    strs = re.findall(r'"([^"\\]{2,80})"', text)
                    addm = 'sub_1419C2430(' in text
                    out.append((cur, sorted(set(gl)), strs[:6], addm))
                cur = None
                continue
            if not line.lstrip().startswith('//'):
                body.append(line)
    for r in out:
        print('%s\t%s\t%s\tAddModule=%s' % (r[0], ','.join(r[1]), ' | '.join(r[2]), r[3]))


if __name__ == '__main__':
    main()
