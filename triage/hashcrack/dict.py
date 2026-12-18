#!/usr/bin/env python3
"""Build cracking dictionaries.

usage: dict.py <exe> <outdir> <srcfile>...
srcfiles: MetaNames.cs, *natives.json, plain word lists (one per line).
Outputs in <outdir>:
  ident.txt     full identifier candidates (original case)
  parts.txt     CamelCase / snake parts, Capitalised, sorted by frequency
  parts_top{N}.txt  most frequent parts
  metanames.tsv hash<TAB>name from CodeWalker MetaName enum (explicit values)
"""
import sys, re, os, json, collections, struct

EXE, OUT = sys.argv[1], sys.argv[2]
SRCS = sys.argv[3:]
os.makedirs(OUT, exist_ok=True)

ident = set()
parts = collections.Counter()
meta = []

ID_RE = re.compile(r'[A-Za-z_][A-Za-z0-9_]{1,63}')
CAMEL = re.compile(r'[A-Z]+(?=[A-Z][a-z])|[A-Z]?[a-z]+|[A-Z]+|[0-9]+')


exe_parts = collections.Counter()
EXE_MODE = [True]


def add_ident(s, w=1):
    if 2 <= len(s) <= 64:
        ident.add(s)
    tgt = exe_parts if EXE_MODE[0] else parts
    for chunk in re.split(r'[_\W]+', s):
        for p in CAMEL.findall(chunk):
            if len(p) >= 2 or p.isdigit():
                tgt[p[:1].upper() + p[1:].lower() if not p.isupper() or len(p) > 4 else p] += w


def exe_strings():
    data = open(EXE, 'rb').read()
    for m in re.finditer(rb'[\x20-\x7e]{4,}', data):
        yield m.group().decode()
    for m in re.finditer(rb'(?:[\x20-\x7e]\x00){4,}', data):
        yield m.group().decode('utf-16le')


n_exe = 0
for s in exe_strings():
    n_exe += 1
    for tok in ID_RE.findall(s):
        add_ident(tok)
    # paths / dotted names: also take last component and full string
    if len(s) <= 80:
        ident.add(s)
        for comp in re.split(r'[/\\:.]', s):
            if comp:
                add_ident(comp)

EXE_MODE[0] = False
with open(os.path.join(OUT, 'ident_exe.txt'), 'w') as f:
    for s in sorted(ident):
        if '\t' not in s and '\n' not in s:
            f.write(s + '\n')
for src in SRCS:
    base = os.path.basename(src)
    if base.endswith('.cs'):
        for m in re.finditer(r'^\s*@?([A-Za-z_][A-Za-z0-9_]*)\s*=\s*(\d+)\s*,', open(src, encoding='utf-8', errors='replace').read(), re.M):
            name, val = m.group(1), int(m.group(2))
            meta.append((val & 0xFFFFFFFF, name))
            add_ident(name, 3)
    elif base.endswith('.json'):
        d = json.load(open(src))
        for ns, fns in d.items():
            add_ident(ns.title())
            for h, info in fns.items():
                n = info.get('name', '')
                if n and not n.startswith('_0x'):
                    add_ident(n.lower().title().replace('_', ''), 2)
                    for p in info.get('params', []):
                        add_ident(p.get('name', ''))
    else:
        for line in open(src, encoding='utf-8', errors='replace'):
            w = line.strip()
            if w and "'" not in w:
                add_ident(w)

with open(os.path.join(OUT, 'ident.txt'), 'w') as f:
    for s in sorted(ident):
        if '\t' not in s and '\n' not in s:
            f.write(s + '\n')
# exe-derived parts only count when they are real words (english list) or
# already occur in a curated source; this drops x86 byte-run garbage.
eng = set()
if os.path.exists('/usr/share/dict/american-english'):
    eng = {w.strip().lower() for w in open('/usr/share/dict/american-english', errors='replace') if w.strip().isalpha()}
known = {p.lower() for p in parts}
for p, c in exe_parts.items():
    if p.lower() in known or (len(p) >= 3 and p.lower() in eng):
        parts[p] += c
plist = [p for p, c in parts.most_common() if not p.isdigit() or len(p) <= 2]
with open(os.path.join(OUT, 'parts.txt'), 'w') as f:
    for p in plist:
        f.write(p + '\n')
for N in (500, 2000, 8000, 30000):
    with open(os.path.join(OUT, f'parts_top{N}.txt'), 'w') as f:
        for p in plist[:N]:
            f.write(p + '\n')
with open(os.path.join(OUT, 'metanames.tsv'), 'w') as f:
    for v, n in meta:
        f.write(f'{v:08x}\t{n}\n')
print('exe strings', n_exe, 'ident', len(ident), 'parts', len(plist), 'meta', len(meta))
