#!/usr/bin/env python3
"""Scan the offline decompile for functions whose body matches a regex.

usage: fnscan.py REGEX [--print] [--max N] [--only FUNCNAME,...]
Prints "func_header_line_no  func_name  match_count" for each matching function.
With --print, prints the whole body of matching functions (capped by --max lines).
Read-only; writes only to stdout.
"""
import re
import sys

SRC = "/media/null/ares/gta6/ext/early_xmas/game_scarlett_master.exe.c"
HDR = re.compile(r'^[A-Za-z_][^;(]*?\b((?:sub|nullsub|j)_[0-9A-F]+|[A-Za-z_][A-Za-z0-9_]*)\((?!.*;\s*$)')


def main():
    pat = re.compile(sys.argv[1])
    do_print = '--print' in sys.argv
    mx = 400
    only = None
    if '--max' in sys.argv:
        mx = int(sys.argv[sys.argv.index('--max') + 1])
    if '--only' in sys.argv:
        only = set(sys.argv[sys.argv.index('--only') + 1].split(','))
    cur = None
    start = 0
    body = []
    hits = 0

    def flush():
        if cur and hits and (only is None or cur in only):
            print(f"{start}\t{cur}\t{hits}")
            if do_print:
                for l in body[:mx]:
                    print("   " + l.rstrip()[:300])

    with open(SRC, 'r', errors='replace') as f:
        for n, line in enumerate(f, 1):
            if line and line[0] not in ' \t{}/#\n' and '(' in line and not line.rstrip().endswith(';'):
                m = HDR.match(line)
                if m:
                    flush()
                    cur = m.group(1)
                    start = n
                    body = [line]
                    hits = 0
                    continue
            if cur is not None:
                if do_print:
                    body.append(line)
                if pat.search(line):
                    hits += 1


    flush()


if __name__ == '__main__':
    main()
