#!/usr/bin/env python3
"""Find functions in the offline dump whose body contains ALL given regex patterns.
usage: cooccur.py PAT1 PAT2 ... ; prints function name and line count. Read-only."""
import re, sys
DUMP = '/media/null/ares/gta6/ext/early_xmas/game_scarlett_master.exe.c'
pats = [re.compile(p) for p in sys.argv[1:]]
name = None; buf = []
hdr = re.compile(r'^// --- Function: (\S+) \(0x([0-9A-F]+)\)')
with open(DUMP, encoding='latin1') as f:
    for line in f:
        m = hdr.match(line)
        if m:
            if name and all(p.search(''.join(buf)) for p in pats):
                print(name, len(buf))
            name = m.group(2); buf = []
            continue
        if name and not line.startswith('// @PTN') and not line.startswith('// D:'):
            buf.append(line)
if name and all(p.search(''.join(buf)) for p in pats):
    print(name, len(buf))
