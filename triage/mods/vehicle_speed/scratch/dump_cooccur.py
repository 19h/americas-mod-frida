#!/usr/bin/env python3
"""Find functions in the offline Hex-Rays dump whose bodies mention ALL given regex patterns.
Usage: python3 -I dump_cooccur.py <dump.c> <regex> [<regex> ...]
Functions are split on lines that start at column 0 with a C declaration containing 'sub_' or a name and '('.
Prints function header line numbers and names to stdout only."""
import re, sys

def main():
    path = sys.argv[1]
    pats = [re.compile(p) for p in sys.argv[2:]]
    head = re.compile(r'^[A-Za-z_][^;]*\b(\w+)\(.*\)\s*$')
    cur_name, cur_line, hits = None, 0, [False] * len(pats)
    n_out = 0
    with open(path, errors='ignore') as f:
        for ln, line in enumerate(f, 1):
            if line and not line[0].isspace() and line[0] not in '{}/#':
                m = head.match(line)
                if m:
                    if cur_name and all(hits):
                        print(cur_line, cur_name); n_out += 1
                        if n_out > 200:
                            return
                    cur_name, cur_line, hits = m.group(1), ln, [False] * len(pats)
                    continue
            for i, p in enumerate(pats):
                if not hits[i] and p.search(line):
                    hits[i] = True
    if cur_name and all(hits):
        print(cur_line, cur_name)

main()
